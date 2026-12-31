// Ridley's grab and what the Baby does to him, on the requests of tests/world/ridley_grab.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/player_change.h"
#include "game/world/ridley_ai.h"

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

struct Node : CAnimatedNode {
    void play(float, const Action& action, uint32_t flags) override { std::printf("plays %s %x\n", action.name.c_str(), flags); }
};
struct Settings : CCharClassRidleyAIComponent {
    using CCharClassRidleyAIComponent::m_presets;
};
struct Ridley : CRidleyAIComponent {
    using CRidleyAIComponent::hold_begins;
    using CRidleyAIComponent::hold_ends;
};

CEntity *his = nullptr, *hers = nullptr;
uint32_t tags = 0;
std::string playing;

struct HerLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        if (hit.m_damage_name == StringId("")) std::printf("hurts %x %x turns -\n", hit.m_kinds, bits(hit.m_damage));   // by his attack part
        else std::printf("hits %x %s whatever %d\n", bits(hit.m_damage), hit.m_damage_name.c_str(), hit.m_whatever && hit.m_by == his);
        return HitResult::kNoHarm;
    }
};

template <int kWhich> int told(lua_State* L) {
    static const char* const kNames[] = {"SetLowModelsVisibility", "LaunchRidleyDrainedALeft", "LaunchRidleyDrainedARight", "LaunchRidleyDrainedBLeft", "LaunchRidleyDrainedBRight"};
    if (kWhich == 0) std::printf("script %s %d\n", kNames[0], lua_toboolean(L, 1));
    else std::printf("script %s -\n", kNames[kWhich]);
    return 0;
}

}  // namespace

int32_t msr::crt::random() { return 5; }
void msr::crt::seed_random(uint32_t) {}
bool msr::game::action_has(const CEntity&, const char* tag) { return (std::strcmp(tag, "Flying") == 0 && tags & 1) || (std::strcmp(tag, "Ridley Ignore Drained") == 0 && tags & 2); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %x\n", name, flags), true; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity& who, const char* name) { return &who == his && playing == name; }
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
    const auto add_function = [](const char* name, lua_CFunction does) { lua_pushcfunction(lua::g_state, does), lua_setfield(lua::g_state, -2, name); };
    add_function("SetLowModelsVisibility", told<0>);
    add_function("LaunchRidleyDrainedALeft", told<1>), add_function("LaunchRidleyDrainedARight", told<2>);
    add_function("LaunchRidleyDrainedBLeft", told<3>), add_function("LaunchRidleyDrainedBRight", told<4>);
    lua_setglobal(lua::g_state, "CurrentScenario");

    his = new CEntity, hers = new CEntity;
    his->on = hers->on = true, his->waits_for_group = hers->waits_for_group = false;
    Settings& settings = *new Settings;
    settings.m_presets = 3, settings.m_drained_first = 0.66f, settings.m_drained_second = 0.33f, settings.m_stage_2_from = 0.8f, settings.m_stage_3_from = 0.55f;
    Ridley& ai = *new Ridley;
    ai.take_settings(&settings, false);
    ai.m_placeholder = false;
    auto& life = *new CEnemyLifeComponent;
    auto& moves = *new CEnemyMovement;
    moves.take_settings(new CCharClassEnemyMovement, false);
    moves.has_states = true;
    auto& navigation = *new CAINavigationComponent;
    auto& colliders = *new CCollisionComponent;
    auto& effects = *new CFXComponent;
    auto& part = *new CRidleyAttackComponent;
    auto& own_grab = *new CGrabComponent;
    auto& kinds = *new CCharClassGrabComponent;
    own_grab.settings = &kinds;
    auto& ball = *new CMorphBallMovement;
    auto& her_life = *new HerLife;
    auto& her_grab = *new CGrabComponent;

    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Node;
    auto& group = *new ActionGroup{StringId("Default")};
    auto* const set = new ActionSet(StringId("FullBody"), 1, &group);
    AnimationTreeFile::Part whole_body;
    whole_body.name = set->name;
    group.sets.add(set->name, set);
    std::map<std::string, Action*> actions;
    for (const char* const each : {"attackgrabinit", "attackgrab", "attackgrabend", "attackgrabturn", "attackgrabwall", "attackgrabwallend", "attackgrabwallendturn", "grabridleysamusleftend", "grabridleysamusrightend", "relax"}) {
        auto* const its = new Action(1);
        its->name = StringId(each), its->set = set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
        set->actions.add(its->name, its);
        actions[each] = its;
    }
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = his, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    animation.m_tree = &tree, animation.m_actions = &group;

    for (CComponent* const each : std::initializer_list<CComponent*>{&ai, &life, &moves, &navigation, &colliders, &effects, &part, &own_grab, &animation}) each->entity = his;
    for (CComponent* const each : std::initializer_list<CComponent*>{&ball, &her_life, &her_grab}) each->entity = hers;
    navigation.pre_begin_play();
    for (const Way each : {Way::kLife, Way::kEnemyLife}) his->ways[size_t(each)] = &life;
    for (const Way each : {Way::kMovement, Way::kEnemyMovement}) his->ways[size_t(each)] = &moves;
    his->ways[size_t(Way::kAI)] = &ai, his->ways[size_t(Way::kAINavigation)] = &navigation, his->ways[size_t(Way::kAIAttack)] = &part, his->ways[size_t(Way::kCollision)] = &colliders;
    hers->ways[size_t(Way::kLife)] = &her_life;
    her_life.m_most = 99, her_life.set_life(99, false);
    auto &usual = *new Collider, &flying = *new Collider;
    ai.m_usual = &usual, ai.m_flying = &flying;
    std::vector<Collider*> claws;
    Collider& ground = *new Collider;

    // While the part is off, an effect's switch is only remembered.
    for (const char* const each : {"tailtrail", "blocking", "meleetrail", "initfireballs", "firesweepinit", "tailprick", "rupture", "whip", "another"}) {
        CFXComponent::Kept& kept = effects.m_kept.emplace_back();
        kept.m_name = StringId(each), kept.m_effect = new HeldEffect;
    }
    static_cast<CComponent&>(effects).enable(false);

    CCharClassRidleyGrabAttack its_grab;
    CRidleyGrabAttack& grab = ai.m_grab;
    grab.m_entity = ai.m_swipe.m_entity = his;
    grab.take_settings(&its_grab);
    game_entities().m_player_is_stepping = true;     // the ball's change waits, so it is only asked for
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.word();
        bool says_flags = true;
        node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
        if (what == "stands") {
            const float x = words.real(), y = words.real(), z = words.real();
            his->place.put_at({x, y, z}), his->place.take_angles({0, words.real(), 0}), hers->place.put_at({words.real(), y, z});
            ai.m_room.least.x = words.real(), ai.m_room.most.x = words.real();
            game_entities().m_player = words.next() ? EntityHandle(hers) : EntityHandle();
            hers->ways[size_t(Way::kMorphBallMovement)] = words.next() ? &ball : nullptr;
            ball.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            for (float* const each : {&ball.kept_touch.m_contact.m_normal.x, &ball.kept_touch.m_contact.m_normal.y, &ball.kept_touch.m_contact.m_normal.z}) *each = words.real();
            tags = words.next();
            his->ways[size_t(Way::kAnimation)] = words.next() ? &animation : nullptr;
            own_grab.m_holder = words.next() ? EntityHandle(hers) : EntityHandle();
            his->ways[size_t(Way::kGrab)] = words.next() ? &own_grab : nullptr;
            hers->ways[size_t(Way::kGrab)] = words.next() ? &her_grab : nullptr;
            says_flags = false;
        } else if (what == "grab") {
            for (bool* const each : {&grab.m_is_on_its_way, &grab.m_is_past, &grab.m_has_her, &grab.m_beats_her, &grab.m_takes_hold}) *each = words.next();
            its_grab.m_stops_from_wall = words.real(), its_grab.m_goes_past = words.real(), its_grab.m_turns_past = words.real();
            const uint32_t which = words.next();
            kinds.m_kinds.clear();
            for (int i = 0; const char* const each : {"grabridleysamusleftinit", "grabridleysamusrightinit", "relax"})
                if (which >> i++ & 1) kinds.m_kinds.emplace_back().m_action = StringId(each);
            playing = words.word();
            says_flags = false;
        } else if (what == "steps") {
            g_game->m_change = PlayerChange::kNone, her_grab.m_state = CGrabComponent::State::kNone;
            grab.step(1 / 30.0f);
            if (g_game->m_change != PlayerChange::kNone)
                std::printf("to samus %d %d %d '%s' %d\n", g_game->m_change_to_place, g_game->m_change_is_forced, int(g_game->m_change_how), g_game->m_change_action.c_str(), g_game->m_change_tries_both);
            if (her_grab.m_state == CGrabComponent::State::kIsAsked) std::printf("asks %s\n", her_grab.m_asked.get() == his ? her_grab.m_grab.m_action.c_str() : "another");
        } else if (what == "ended") {
            const bool is_one = words.next();        // else it is something else that ended, of which ours isn't told
            const std::string name = words.word();
            if (is_one) grab.action_ended(*actions[name]);
        } else if (what == "touches") {
            colliders.m_rows.clear();
            for (const char* const each : {"grab", "grabloop", "grabend"})
                if (const uint32_t layers = words.next()) colliders.add(StringId(each), StringId(each), 0, "SPHERE").m_layers = uint16_t(layers);
            part.m_attack = words.next() ? static_cast<CAttack*>(&grab) : &ai.m_swipe;
            Hit hit;
            hit.m_damage = 7;
            const bool holds = her_grab.is_in_grab();
            her_grab.m_state = CGrabComponent::State::kNone;
            const HitResult answer = part.hurt(*hers, hit, &usual);
            std::printf("answers %d\n", answer == HitResult::kCannotBeHurt ? 7 : 0);
            if (holds) std::puts("she is held");
            part.m_attack = nullptr;
        } else if (what == "drains") {
            const uint32_t does = words.next();
            ai.m_preset = int32_t(words.next()), life.m_most = words.real(), life.m_life = words.real();
            const uint32_t before = words.next();
            ai.m_was_drained[0] = before & 1, ai.m_was_drained[1] = before >> 1;
            her_life.m_only_reacts = false, ai.m_cries_again_in = 1;
            if (does == 0) {
                ai.was_hurt(Hit{});
                std::printf("reacts %d\n", her_life.m_only_reacts);
            } else {
                moves.state = CEnemyMovement::State::kFlying;
                ai.happened(94, nullptr);
                std::printf("drained %d %d wants %d state %d\n", ai.m_was_drained[0], ai.m_was_drained[1], int(ai.m_wants), int(moves.state));
            }
            says_flags = false;
        } else if (what == "blow") {
            CTunableCharClassAttackComponent::s_tunable.ridley_grab = words.real();
            ai.happened(6, nullptr);
        } else if (what == "ends_effects") {
            his->ways[size_t(Way::kFX)] = words.next() ? &effects : nullptr;
            for (CFXComponent::Kept& each : effects.m_kept) each.m_was_on = true;
            ai.happened(174, nullptr);
            std::vector<std::string> off;
            for (const CFXComponent::Kept& each : effects.m_kept)
                if (!each.m_was_on) off.push_back(each.m_name.c_str());
            std::ranges::sort(off);
            std::printf("off ");
            for (const std::string& each : off) std::printf(&each == &off.front() ? "%s" : " %s", each.c_str());
            std::puts("");
            says_flags = false;
        } else if (what == "holds") {
            if (words.next() == 0) ai.hold_begins();
            else {
                ai.hold_ends();
                const NavigationOrder& its = navigation.mode()->m_order;
                const auto* const stands = dynamic_cast<const StandingMode*>(navigation.mode());
                const Vector3 look = its.look.value_or(Vector3{}), at = stands->m_to_stand.place.value_or(Vector3{});
                std::printf("stands 1 looks %x %x %x much %x at %x %x %x\n", bits(look.x), bits(look.y), bits(look.z), bits(stands->m_to_stand.how_much.value_or(-7.0f)), bits(at.x), bits(at.y), bits(at.z));
            }
        } else if (what == "goes_over") {
            NamedValues values;
            values.set(StringId("State"), words.word().c_str());
            moves.state = CEnemyMovement::State::kNone;
            moves.happened(95, values);
            std::printf("state %d\n", int(moves.state));
            says_flags = false;
        }
        if (says_flags) std::printf("flags %d %d %d %d %d\n", grab.m_is_on_its_way, grab.m_is_past, grab.m_has_her, grab.m_beats_her, grab.m_takes_hold);
        std::puts("."), std::fflush(stdout);
    }
}
