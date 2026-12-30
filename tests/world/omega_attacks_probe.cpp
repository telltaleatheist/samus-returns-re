// What an Omega attacks with from near by, on the requests of tests/world/omega_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_turns.h"
#include "game/world/ball_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/omega_ai.h"
#include "game/world/omega_attacks.h"
#include "game/world/omega_plasma.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

#include "effects_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    bool ends() { return (line >> std::ws).eof(); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x", action.name.c_str(), bits(seconds), flags), begins = true; }
    bool begins = false;
};

struct Part : CAIAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool, int32_t frame) override { return std::printf("attacks %s %x %x %d\n", action.c_str(), bits(seconds), flags, frame), false; }
    void end_attack() override { std::puts("ends"); }
};

struct Neck : CLookAtPosControl {
    Neck() { m_control = std::make_unique<JointControl>(); }
    void started() override { m_control->m04 = 1, std::puts("neck turned on"); }
    void stopped() override { m_control->m04 = 0, std::puts("neck turned off"); }
};

struct Creature {
    CCharClassOmegaAIComponent settings;
    COmegaAIComponent ai;
    CCharClassEnemyMovement moves_settings;
    CEnemyMovement moves;
    Part attacks;
    CGrabComponent holds;
    // In the order of the test.
    CAttack* attack(uint32_t which) { return std::initializer_list<CAttack*>{&ai.m_claw, &ai.m_bite, &ai.m_crushing_jump, &ai.m_slap, &ai.m_tail, &ai.m_stream, &ai.m_front, &ai.m_arc, &ai.m_quake, &ai.m_pool}.begin()[which]; }
};

std::set<std::string> her_tags;
const ActionCall::Span* fires = nullptr;               // what its action says of its plasma
std::vector<int32_t> drawn;                          // what comes next of random numbers

void show(const CCharClassAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    std::printf(" alike '%s'\n", its.m_alike.c_str());
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far,
                                  std::bit_cast<float>(one.m_player_is), one.m_at_end_for, one.m_at_end_less_than})
            std::printf(" %x", bits(value));
        std::printf(" %d %d %d %d", one.m_enabled, one.m_looks_to_target, one.m_looks_away, one.m_minds_distance);
        for (const String& place : one.m_past) std::printf(" past %s", place.c_str());
        for (const String& place : one.m_short_of) std::printf(" %s", place.c_str());
        std::puts("");
    }
    const auto* const chooses = dynamic_cast<const CCharClassInitSelectorAttack*>(&its);
    if (!chooses) return;
    std::printf("near %x %x looks %x\n", bits(chooses->m_least), bits(chooses->m_most), bits(chooses->m_looks_for));
    for (const auto& each : chooses->m_choices) std::printf("choice '%s' %x %x %x\n", each.m_action.c_str(), bits(each.m_ahead), bits(each.m_behind), bits(each.m_target_spins));
}

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return game_entities().m_player.get() == &who && her_tags.contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string(tag) == "FX Control" ? fires : nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s bf800000 %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity& entity = *new CEntity;                  // these stay to the end
    auto* const player = new CEntity;
    auto& samus = *new CSamusMovement;
    auto& ball = *new CMorphBallMovement;
    auto& her_life = *new CPlayerLifeComponent;
    samus.entity = ball.entity = her_life.entity = player;
    auto& ground = *new Collider;
    // An animation part that has the actions and tells what it begins.
    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Node;
    auto& group = *new ActionGroup{StringId("Default")};
    auto* const set = new ActionSet(StringId("FullBody"), 1, &group);
    AnimationTreeFile::Part whole_body;
    whole_body.name = set->name;
    group.sets.add(set->name, set);
    const auto add_action = [&](const std::string& name) {
        auto* const its = new Action(1);
        its->name = StringId(name.c_str()), its->set = set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
        set->actions.add(its->name, its);
    };
    for (const char* const each : {"attackclaw1end", "attackclaw2", "attackclaw2fast", "attackclaw2end", "attackclaw3", "attackclaw3fast", "attacktail1end", "attacktail2", "attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter", "attackslap"}) add_action(each);
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = &entity, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    animation.entity = &entity, animation.m_tree = &tree, animation.m_actions = &group;
    entity.drift_factor = 0.5f, entity.on = player->on = true, entity.waits_for_group = false;
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    auto& neck = *new Neck;
    static const AnimationTreeFile::Part its_neck{.name = StringId("neck")};
    neck.m_part = &its_neck;
    tree.m_controls.push_back(std::unique_ptr<CBoneControl>(&neck));
    g_level_shapes = new LevelShapes;                // without a wall
    ActionCall::Span spans[3];                       // nothing of its plasma, a text, and something else
    for (ActionCall::Span& each : spans) each.arguments = std::make_unique<NamedValues>();
    spans[1].arguments->set(StringId("Enabled"), "plasmablast"), spans[2].arguments->set(StringId("Enabled"), true);
    CCharClassMovementComponent her_settings;
    her_settings.name = StringId("MOVEMENT"), samus.settings = &her_settings;
    auto& model = *new CModelUpdaterComponent;        // without a model
    Creature* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            neck.m28 = neck.m2C = 0, neck.m58 = neck.m5A = 0, neck.m74 = neck.m78 = 10;
            std::ranges::fill(neck.m40, 0), std::ranges::fill(neck.m5C, 0);
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false), now->moves.take_settings(&now->moves_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->attacks), static_cast<CComponent*>(&now->holds)}) each->entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kModelUpdater)] = &model;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            for (uint32_t i = 0; i < 10; ++i) now->attack(i)->m_entity = &entity;
        } else if (what == "settings") {
            CCharClassOmegaAIComponent& its = now->settings;
            its.m_short_distance = 300, its.m_long_distance = 600;
            for (uint32_t i = 0; i < 10; ++i) show(*now->attack(i)->m_its);
            std::printf("'%s' '%s'\n", its.m_bite.m_longer.c_str(), its.m_bite.m_shorter.c_str());
            const CCharClassOmegaCrushingJumpAttack& leap = its.m_crushing_jump;
            std::printf("'%s' '%s' %x %x\n", leap.m_shorter.c_str(), leap.m_shortest.c_str(), bits(leap.m_shorter_within), bits(leap.m_shortest_within));
            std::printf("'%s' '%s' '%s' %x\n", its.m_arc.m_down.c_str(), its.m_arc.m_up.c_str(), its.m_stream.m_end.c_str(), bits(its.m_stream.m_far));
            for (const CCharClassOmegaStalactiteWaveAttack* const each : {static_cast<const CCharClassOmegaStalactiteWaveAttack*>(&its.m_quake), static_cast<const CCharClassOmegaStalactiteWaveAttack*>(&its.m_pool)}) std::printf("'%s' %x %x\n", each->m_end.c_str(), bits(each->m_seconds), bits(each->m_between));
            std::printf("%x %x\n", bits(its.m_pool.m_fast), bits(its.m_pool.m_most));
        } else if (what == "stands") {
            now->settings.m_follows = CCharClassAIComponent::Follows(words.next());
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            entity.place.take_matrix(at);
            now->moves.look = {words.real(), 0, 0};
            GroundPath& path = now->ai.m_path;
            path.clear();
            while (!words.ends()) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "points") {
            level.m_points.clear(), now->ai.m_landmarks.clear();
            for (const std::string name : {"LM_SlapLeft", "LM_SlapRight", "LM_PlasmaArcLeft", "LM_PlasmaArcRight"}) {
                const bool there = words.next();
                const float x = words.real();
                const float angle = words.real();
                const bool renamed = words.next();
                const auto add = [&](const std::string& its_name, float its_x) {
                    LevelPoint point;
                    point.name = StringId(its_name.c_str()), point.at = {its_x, 0, 0}, point.angles = {0, angle, 0};
                    level.m_points.push_back(point);
                };
                if (there) add(renamed ? name + "_001" : name, x);
                if (there && renamed) add(name, 1e6f);
                if (renamed) now->ai.m_landmarks.append({String(name.c_str()), String((name + "_001").c_str())});
            }
        } else if (what == "her") {
            const bool is_a_ball = words.next();
            CPlayerMovement& hers = is_a_ball ? static_cast<CPlayerMovement&>(ball) : samus;
            for (const Way each : {Way::kMovement, Way::kPlayerMovement}) player->ways[size_t(each)] = &hers;
            player->ways[size_t(Way::kSamusMovement)] = is_a_ball ? nullptr : &samus, player->ways[size_t(Way::kMorphBallMovement)] = is_a_ball ? &ball : nullptr;
            player->parts.clear();
            if (!is_a_ball) player->parts.append(&samus);
            game_entities().m_player = EntityHandle(words.next() ? player : nullptr);
            const float x = words.real(), y = words.real();
            player->place.put_at({x, y, 0});
            player->mC0 = words.real();
            hers.in_air = words.next();
            const uint32_t tags = words.next();
            her_tags.clear();
            if (tags & 1) her_tags.insert("Crouch");
            if (tags & 2) her_tags.insert("Hang");
            ball.moves_as = BallWay(words.next());
            hers.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            hers.kept_touch.m_contact.m_normal = {0, words.real(), 0};
            const uint32_t life = words.next();
            player->ways[size_t(Way::kLife)] = life ? &her_life : nullptr;
            her_life.m_cannot_be_hurt = life == 2, her_life.m_not_hurt_for = life == 3 ? 1.0f : 0.0f;
        } else if (what == "may") {
            const uint32_t which = words.next();
            const auto number = int32_t(words.next());
            now->ai.m1A0 = now->ai.m_reached = true, now->ai.m_on_screen_for = now->ai.m198 = 5;
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            asked.m_near = asked.m_far = words.real();
            asked.m_minds_look = words.next();
            now->ai.m_has_shell = words.next(), now->ai.m_target_there = words.next();
            now->ai.m_at_end_for = words.real();
            now->ai.m_forced_attack = StringId(words.text().c_str());
            entity.ways[size_t(Way::kGrab)] = &now->holds;
            now->holds.m_free_seconds = words.real();
            std::printf("may %u %d\n", which, now->attack(which)->may_be_chosen(asked, number));
            entity.ways[size_t(Way::kGrab)] = nullptr;
        } else if (what == "short") {
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            asked.m_near = asked.m_far = words.real();
            now->ai.m_at_end_for = 0;
            CCharClassAttack& slap = now->settings.m_slap;
            const float least = std::exchange(slap.m_least_distance, words.real()), most = std::exchange(slap.m_most_distance, words.real());
            std::printf("stands short %d\n", slap.m_presets[0]->allows(asked, slap));
            slap.m_least_distance = least, slap.m_most_distance = most;
        } else if (what == "bite") {
            now->ai.m_last_bite = StringId(words.text().c_str());
            now->settings.m_bite.m_longer = StringId(words.text().c_str()), now->settings.m_bite.m_shorter = StringId(words.text().c_str());
            drawn = {int32_t(words.next())};
            std::printf("begins with '%s'\n", now->settings.m_bite.action(entity).c_str());
        } else if (what == "leap") {
            std::printf("leaps '%s'\n", now->settings.m_crushing_jump.action(entity).c_str());
        } else if (what == "begun") {
            const uint32_t which = words.next();
            now->ai.m_last_bite = StringId(words.text().c_str());
            node.m_playing.m28 = set->find(StringId(words.text().c_str()), 0);
            now->ai.attack_begun(*now->attack(which));
            std::printf("last '%s'\n", now->ai.m_last_bite.c_str());
        } else if (what == "listens") {
            auto& its = static_cast<COmegaStrikes&>(*now->attack(words.next()));
            now->ai.m_used_tail = words.next();
            its.begins();
            if (its.m_listened.get()) std::puts("listens");
            its.ends();
            if (!its.m_listened.get()) std::puts("no longer");
            std::printf("used %d\n", now->ai.m_used_tail);
        } else if (what == "ended") {
            auto& its = static_cast<COmegaStrikes&>(*now->attack(words.next()));
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            now->ai.m_used_tail = words.next();
            drawn = {int32_t(words.next())};
            node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
            const bool stays = its.action_ended(ended);
            if (std::exchange(node.begins, false)) std::printf(" %d\n", int(node.m_playing.m10 * 30 + 0.5f));
            std::printf("stays %d drawn %zu\n", stays, 1 - drawn.size());
        } else if (what == "spins") {
            samus.spin_seconds = words.real();
        } else if (what == "arc") {
            COmegaPlasmaArcAttack& its = now->ai.m_arc;
            its.begins();
            for (uint32_t times = words.next(); times--;) {
                drawn = {int32_t(words.next())};
                its.event_148();
                std::printf("from %d %x %d %d\n", int(its.m_from), bits(its.m_behind_for), its.m_from_below, its.m_from_above);
            }
            drawn.clear();
        } else if (what == "behind") {
            const uint32_t which = words.next();
            now->ai.m_target_inside = words.next();
            const uint32_t from = words.next(), tag = words.next();
            fires = tag ? &spans[tag - 1] : nullptr;
            CAttack& its = *now->attack(which);
            its.begins();
            now->ai.m_arc.m_from = COmegaPlasmaArcAttack::From(int32_t(from) - 1);
            while (!words.ends()) its.step(words.real()), say_effects(), std::puts("step");
            std::printf("behind for %x\n", which == 7 ? bits(now->ai.m_arc.m_behind_for) : 0);
            fires = nullptr;
        } else if (what == "looks") {
            COmegaPlasmaStreamAttack& its = now->ai.m_stream;
            its.begins();
            neck.m_control->m04 = 0;
            ball.real_speed.x = words.real();
            while (!words.ends()) {
                const uint32_t does = words.next();
                const float x = words.real();
                player->place.put_at({x, player->place.place().y, 0});
                does == 0 ? its.event_148() : does == 1 ? its.event_142() : its.ends();
                std::printf("looks %d neck", its.m_looks);
                for (const float each : {neck.m28, neck.m2C, neck.m40[0], neck.m40[1], neck.m40[2], neck.m5C[3], neck.m5C[4], neck.m5C[5], neck.m78}) std::printf(" %x", bits(each));
                std::printf(" %x\n", uint32_t(neck.m58) | uint32_t(neck.m5A) << 16);
            }
        } else if (what == "goes~on") {
            NamedValues given;
            const uint32_t how = words.next();
            const std::string action = words.text();
            const auto set = [&](uint32_t bit, const char* name) {
                const float value = words.real();
                if (!(how >> bit & 1)) return;
                if (how >> (bit + 4) & 1) given.set(StringId(name), int32_t(value));
                else given.set(StringId(name), value);
            };
            given.set(StringId("Action"), action.c_str());
            set(0, "Probability"), set(1, "Check Player Min Distance"), set(2, "Check NavPath Min Distance");
            drawn = {int32_t(words.next())};
            now->ai.happened(146, &given);
            drawn.clear();
        } else if (what == "done") {
            g_game->m_game_time = words.real();
            now->ai.remember(*now->attack(words.next()));
        } else if (what == "order") {
            attack_turns().join(entity);
            for (AttackTurns::Member& member : attack_turns().m_members) member.m_distance = words.real();
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            const uint32_t preset = words.next(), who = words.next();
            const bool by_distance = words.next();
            asked.m_abused = words.next();
            for (CAttack* const each : now->ai.m_attacks)
                for (uint32_t i = 0; i < 10; ++i)
                    if (each == now->attack(i) && who >> i & 1) asked.m_may.append(each);
            drawn.clear();
            while (!words.ends()) drawn.insert(drawn.begin(), int32_t(words.next()));
            const size_t before = drawn.size();
            now->ai.order_attacks(asked, int32_t(preset), by_distance);
            std::printf("order ");
            for (const CAttack* const each : asked.m_may)
                for (uint32_t i = 0; i < 10; ++i)
                    if (each == now->attack(i)) std::printf("%u", i);
            std::printf(" drawn %zu\n", before - drawn.size());
            drawn.clear();
        } else if (what == "at~end") {
            now->ai.m_arena_margin = words.real();
            for (std::optional<Vector3>* const each : {&now->ai.m_arena_left, &now->ai.m_arena_right}) {
                const bool there = words.next();
                const float x = words.real();
                *each = there ? std::optional(Vector3{x, 0, 0}) : std::nullopt;
            }
            now->ai.m_at_end_for = words.real();
            now->ai.CBossAIComponent::step(words.real());
            std::printf("at end %x\n", bits(now->ai.m_at_end_for));
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
