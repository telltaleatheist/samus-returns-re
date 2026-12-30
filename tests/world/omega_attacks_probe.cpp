// What an Omega attacks with from near by, on the requests of tests/world/omega_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/world/ball_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/omega_ai.h"
#include "game/world/omega_attacks.h"
#include "game/world/player_life.h"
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
    bool ends() { return (line >> std::ws).eof(); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x", action.name.c_str(), bits(seconds), flags), begins = true; }
    bool begins = false;
};

struct Creature {
    CCharClassOmegaAIComponent settings;
    COmegaAIComponent ai;
    CCharClassEnemyMovement moves_settings;
    CEnemyMovement moves;
    CAIAttackComponent attacks;
    CGrabComponent holds;
    // In the order of the test.
    CAttack* attack(uint32_t which) { return std::initializer_list<CAttack*>{&ai.m_claw, &ai.m_bite, &ai.m_crushing_jump, &ai.m_slap, &ai.m_tail}.begin()[which]; }
};

std::set<std::string> her_tags;
std::vector<int32_t> drawn;                          // what comes next of random numbers

void show(const CCharClassAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    std::puts("");
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far,
                                  std::bit_cast<float>(one.m_player_is), one.m_at_end_for, one.m_at_end_less_than})
            std::printf(" %x", bits(value));
        std::printf(" %d %d %d %d", one.m_enabled, one.m_looks_to_target, one.m_looks_away, one.m_minds_distance);
        for (const String& place : one.m_short_of) std::printf(" %s", place.c_str());
        std::puts("");
    }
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
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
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
    entity.on = player->on = true, entity.waits_for_group = false;
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    Creature* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false), now->moves.take_settings(&now->moves_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->attacks), static_cast<CComponent*>(&now->holds)}) each->entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            for (uint32_t i = 0; i < 5; ++i) now->attack(i)->m_entity = &entity;
        } else if (what == "settings") {
            CCharClassOmegaAIComponent& its = now->settings;
            its.m_short_distance = 300, its.m_long_distance = 600;
            for (uint32_t i = 0; i < 5; ++i) show(*now->attack(i)->m_its);
            std::printf("'%s' '%s'\n", its.m_bite.m_longer.c_str(), its.m_bite.m_shorter.c_str());
            const CCharClassOmegaCrushingJumpAttack& leap = its.m_crushing_jump;
            std::printf("'%s' '%s' %x %x\n", leap.m_shorter.c_str(), leap.m_shortest.c_str(), bits(leap.m_shorter_within), bits(leap.m_shortest_within));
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
            for (const std::string name : {"LM_SlapLeft", "LM_SlapRight"}) {
                const bool there = words.next();
                const float x = words.real();
                const bool renamed = words.next();
                const auto add = [&](const std::string& its_name, float its_x) {
                    LevelPoint point;
                    point.name = StringId(its_name.c_str()), point.at = {its_x, 0, 0};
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
