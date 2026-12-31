// Ridley's attacks with his tail, on the requests of tests/world/ridley_tail.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/lua/lua_api.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/model_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/shock_wave.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::string row(std::initializer_list<float> them) {
    std::string its;
    char one[16];
    for (const float each : them) std::snprintf(one, sizeof one, " %x", bits(each)), its += one;
    return its;
}

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string word() { std::string value; return line >> value, value; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x\n", action.name.c_str(), bits(seconds), flags); }
};

// The file of the wave, which is that part alone.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("SHOCKWAVE"), text("CShockWaveComponent");
        put(int32_t{0}), put(0.0f), put(int32_t{0});
        put(int32_t{0});
        put(int32_t{0});                             // no actions
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

CEntity *his = nullptr, *hers = nullptr;
uint32_t tags = 0;
bool is_down = false, spins = false, ignores_end = false;

struct Settings : CCharClassRidleyAIComponent {
    using CCharClassRidleyAIComponent::m_presets;
};
struct Part : CRidleyAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
};

void say(const char* name, const CCharClassRidleyAttack& its, std::initializer_list<float> own) {
    std::printf("%s '%s' '%s' %d %d %d %d %d", name, its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, its.m_hears_actions);
    std::printf("%s %x", row({its.m_on_screen_for, its.m_after_begin}).c_str(), its.m_target_is);
    std::printf("%s %x", row({its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_after_fight_began}).c_str(), uint32_t(its.m_left_out));
    std::printf("%s%s\n", row({its.m_most_height, its.m_least_distance, its.m_most_distance, its.m_after_hold, its.m_least_to_edge, its.m_target_least_to_edge}).c_str(), row(own).c_str());
    for (int32_t i = 0; const auto* const each = dynamic_cast<const CAttackPreset_Default*>(its.preset(i)); ++i) {
        std::printf("  %d %d %d", each->m_enabled, each->m_looks_to_target, each->m_looks_away);
        std::printf("%s", row({each->m_least_pause, each->m_most_pause, each->m_again_after, each->m_abuse_time, each->m_near, each->m_medium, each->m_far, each->m_abused_near, each->m_abused_medium, each->m_abused_far}).c_str());
        std::printf(" %x%s\n", each->m_player_is, row({each->m_at_end_for, each->m_at_end_less_than}).c_str());
    }
}

int told(lua_State*) { return 0; }

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& entity, const char* tag) {
    const std::string its = tag;
    if (&entity == hers) return its == "Spin Jump" && spins;
    return its == "Flying" ? tags & 1 : its == "Ignore Attack" ? tags >> 2 & 1 : its == "Ridley Lock To Ground" ? is_down : its == "Ridley Ignore Tail Sweep End" && ignores_end;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    lua::g_state = lua::new_state();
    lua::open_libraries(lua::g_state);
    script::add_game_to_scripts(lua::g_state);
    lua_newtable(lua::g_state);
    lua_pushcfunction(lua::g_state, told);
    lua_setfield(lua::g_state, -2, "OnRidleyPresetChange");
    lua_setglobal(lua::g_state, "CurrentScenario");
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    auto& classes = *new ActorClasses(files);
    classes.load(StringId("ridleytailprickshockwave"), "memory:wave");

    his = new CEntity, hers = new CEntity;
    his->on = hers->on = true, his->waits_for_group = hers->waits_for_group = false;
    auto& settings = *new Settings;
    settings.m_least_chase = settings.m_most_chase = 0;
    auto& ai = *new CRidleyAIComponent;
    ai.take_settings(&settings, false);
    ai.m_placeholder = false;
    auto& life = *new CEnemyLifeComponent;
    auto& moves = *new CEnemyMovement;
    moves.take_settings(new CCharClassEnemyMovement, false);
    moves.has_states = true;
    auto& part = *new Part;
    auto& model = *new CModelUpdaterComponent;
    model.m_held = new HeldModel;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(1);
    skeleton->m_settled = true;
    Joint& joint = skeleton->m_joints[0];
    object->m_skeleton.reset(skeleton);
    model.m_held->m_object.m_item->m_drawn = object;

    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Node;
    auto& group = *new ActionGroup{StringId("Default")};
    auto* const set = new ActionSet(StringId("FullBody"), 1, &group);
    AnimationTreeFile::Part whole_body;
    whole_body.name = set->name;
    group.sets.add(set->name, set);
    const auto add_action = [&](const char* name) {
        auto* const its = new Action(1);
        its->name = StringId(name), its->set = set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
        set->actions.add(its->name, its);
        return its;
    };
    Action* const ended[] = {add_action("attacktailsweepwall"), add_action("attacktailsweepturn"), add_action("attacktailsweepwallend")};
    add_action("attacktailsweepwallendturn"), add_action("airrelax");
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = his, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    animation.m_tree = &tree, animation.m_actions = &group;
    for (CComponent* const each : std::initializer_list<CComponent*>{&ai, &life, &moves, &part, &model, &animation}) each->entity = his;
    his->ways[size_t(Way::kLife)] = &life, his->ways[size_t(Way::kAI)] = &ai, his->ways[size_t(Way::kAIAttack)] = &part, his->ways[size_t(Way::kAnimation)] = &animation, his->ways[size_t(Way::kModelUpdater)] = &model;
    for (const Way each : {Way::kMovement, Way::kEnemyMovement}) his->ways[size_t(each)] = &moves;

    auto& samus = *new CSamusMovement;
    auto& ball = *new CMorphBallMovement;
    samus.entity = ball.entity = hers;
    hers->ways[size_t(Way::kSamusMovement)] = &samus;
    auto& ground = *new Collider;
    ai.m_usual = ai.m_flying = new Collider;

    CCharClassRidleyTailPricksAttack pricks;
    CCharClassRidleyTailPricksAdvancedAttack advanced;
    CCharClassRidleyCircularTailAttack circle;
    CCharClassRidleyTailSweepAttack sweep;
    struct Row { const char* name; CRidleyAttack& attack; CCharClassRidleyAttack* its; };
    const Row rows[] = {{"pricks", ai.m_tail_pricks, &pricks}, {"advanced", ai.m_tail_pricks_advanced, &advanced}, {"circle", ai.m_circular_tail, &circle}, {"sweep", ai.m_tail_sweep, &sweep}, {"stomp", ai.m_stomp, nullptr}};
    for (const Row& each : rows) {
        each.attack.m_entity = his;
        if (!each.its) continue;
        each.its->m_on_screen = each.its->m_after_pause = each.its->m_hears_actions = false, each.its->m_flying = CCharClassAttack::Flying::kOnly;
        each.attack.take_settings(each.its);
    }
    const auto attack_of = [&rows](const std::string& name) -> CRidleyAttack* {
        for (const Row& each : rows)
            if (each.name == name) return &each.attack;
        return nullptr;
    };
    auto& waiting = game_entities().m_waiting;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.word();
        node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
        if (what == "settings") {
            Settings fresh;
            for (float* const each : {&fresh.m_sweep_least_to_wall, &fresh.m_sweep_stops_from_wall, &fresh.m_sweep_goes_past, &fresh.m_shock_wave_radius}) *each = words.real();
            fresh.add_attacks();
            say("pricks", fresh.m_tail_pricks, {}), say("advanced", fresh.m_tail_pricks_advanced, {fresh.m_tail_pricks_advanced.m_shock_wave_radius});
            say("circle", fresh.m_circular_tail, {fresh.m_circular_tail.m_most_above, fresh.m_circular_tail.m_least_above, fresh.m_circular_tail.m_not_down_for});
            say("sweep", fresh.m_tail_sweep, {fresh.m_tail_sweep.m_stops_from_wall, fresh.m_tail_sweep.m_goes_past});
        } else if (what == "stands") {
            const float x = words.real(), y = words.real();
            his->place.put_at({x, y, 0}), his->place.take_angles({0, words.real(), 0});
            const float x2 = words.real(), y2 = words.real();
            hers->place.put_at({x2, y2, words.real()});
            ai.m_room.least.x = words.real(), ai.m_room.least.y = words.real(), ai.m_room.most = {words.real(), 9000};
            game_entities().m_player = words.next() ? EntityHandle(hers) : EntityHandle();
            moves.state = CEnemyMovement::State(words.next());
            tags = words.next(), is_down = words.next();
            ai.m_target_low_for = words.real(), ai.m_not_down_for = words.real();
            spins = words.next(), samus.space_jumps = spins;
            hers->ways[size_t(Way::kMorphBallMovement)] = words.next() ? &ball : nullptr;
            ball.moves_as = BallWay(words.next()), ball.in_air = words.next();
            ball.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            const float to_side = words.real();
            ball.kept_touch.m_contact.m_normal = {to_side, words.real(), 0};
            ball.real_speed = {words.real(), 0, 0};
        } else if (what == "may") {
            const std::string name = words.word();
            const int32_t preset = int32_t(words.next());
            ai.m1A0 = words.next();
            AttackAsked asked;
            asked.m_own = his, asked.m_far = words.real(), asked.m_near = words.real();
            settings.m_flies_at = words.real();
            const float one = words.real(), two = words.real(), three = words.real();
            circle.m_most_above = one, circle.m_least_above = two, circle.m_not_down_for = three;
            const CRidleyAttack& its = *attack_of(name);
            // What all attacks ask of a target's distance isn't this test's.
            const bool specific = its.may_be_chosen(asked, preset);
            std::printf("may %d\n", specific);
            if (name == "advanced" || name == "sweep") {
                float least = 0, most = 0;
                its.distances(0, &least, &most);
                std::printf("distances%s\n", row({least, most}).c_str());
            }
        } else if (what == "gives_up") ai.m_circular_tail.event_148();
        else if (what == "wave") {
            const float x = words.real(), y = words.real(), z = words.real();
            joint.m_in_model = scale_matrix(1, 1, 1);
            joint.m_in_model.rows[0][3] = x, joint.m_in_model.rows[1][3] = y, joint.m_in_model.rows[2][3] = z;
            CTunableCharClassAttackComponent::s_tunable.ridley_tail_pricks_advanced_shockwave = words.real();
            joint.m_name = StringId(words.next() ? "C10_Tail_SKN" : "another");
            ai.m_prick_wave = EntityHandle();
            ai.m_tail_pricks_advanced.event_148();
            CEntity* const made = waiting.empty() ? nullptr : *waiting.begin();
            if (made) {
                const ShockWave& so = static_cast<const CShockWaveComponent&>(*made->part(StringId("SHOCKWAVE"))).m_so;
                std::printf("sends %s '%s'%s at%s side %x all %d floor %d%s '%s' from %d aeion %d off %d\n", so.m_actor.c_str(), so.m_hit.m_damage_name.c_str(), row({so.m_hit.m_damage}).c_str(), row({so.m_at.x, so.m_at.y, so.m_at.z}).c_str(),
                            so.m_side, so.m_reaches_all, so.m_on_floor, row({so.m_most, so.m_wide, so.m_tilt, so.m_seconds, so.m_stays, so.m_speed, so.m_goes, so.m_right, so.m_left}).c_str(), so.m_effect.c_str(),
                            so.m_from.get() != nullptr, so.m_aeion.has_value(), so.m_disables_for.has_value());
                std::printf("turned%s kept %d\n", row({made->place.angles().y}).c_str(), ai.m_prick_wave.get() == made);
            }
            if (const uint32_t stage = words.next()) {
                ai.m_preset = int32_t(stage), life.m_state = CLifeComponent::State::kAlive, ai.m_stage_was_seen = true;
                ai.step(0);
                std::printf("gone %d\n", made && made->is_going);
            }
            waiting.clear();
        } else if (what == "sweep") {
            sweep.m_stops_from_wall = words.real(), sweep.m_goes_past = words.real(), ignores_end = words.next();
            ai.m_tail_sweep.begins();
            for (int i = 0; i < 2; ++i) {
                ai.m_tail_sweep.step(1.0f / 30);
                std::printf("stops %d\n", ai.m_tail_sweep.m_stops);
            }
            node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
            std::printf("goes on %d\n", ai.m_tail_sweep.action_ended(*ended[words.next()]));
        } else if (what == "order" || what == "begun") {
            CRidleyAttack* const which = attack_of(words.word());
            const int32_t stage = int32_t(words.next());
            life.m_most = life.m_life = words.real(), settings.m_stage_3_from = words.real(), settings.m_sweep_forced_from = words.real();
            ai.m_preset = stage, ai.m_has_swept = words.next(), ai.m_has_swept_fire = true, settings.m_presets = int32_t(words.next());
            CAttack* const last = attack_of(words.word());
            if (what == "begun") {
                ai.attack_begun(*which);
                std::printf("swept %d\n.\n", ai.m_has_swept);
                continue;
            }
            List<AttackDone> done;
            if (last) done.append({.m_attack = last});
            AttackAsked asked;                       // of nobody, so what goes first stays as it is
            asked.m_done = &done;
            for (std::string name; words.line >> name;) asked.m_may.append(attack_of(name));
            ai.order_attacks(asked, stage, false);
            std::printf("order");
            for (const CAttack* const each : asked.m_may)
                for (const Row& one : rows)
                    if (&one.attack == each) std::printf(" %s", one.name);
            std::puts(asked.m_may.empty() ? " " : "");
        }
        std::puts(".");
    }
}
