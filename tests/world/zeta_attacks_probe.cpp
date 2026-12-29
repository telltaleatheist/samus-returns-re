// A Zeta's bite and its leap, on the requests of tests/world/zeta_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/samus_movement.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_attacks.h"
#include "game/world/zeta_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x", action.name.c_str(), bits(seconds), flags), begins = true; }
    bool begins = false;
};
struct Moves : CZetaMovement {
    void has(Collider* one) { m_usual = one; }
};

struct Creature {
    CCharClassZetaAIComponent settings;
    CZetaAIComponent ai;
    Moves moves;
    CAINavigationComponent navigation;
    CAIAttackComponent attacks;
    CGrabComponent holds;
    CAttack* attack(uint32_t which) { return which ? static_cast<CAttack*>(&ai.m_jump) : &ai.m_bite; }
    CCharClassZetaAttack& its(uint32_t which) { return which ? static_cast<CCharClassZetaAttack&>(settings.m_jump) : settings.m_bite; }
};

std::set<std::string> her_tags;
std::vector<int32_t> drawn;                          // what comes next of random numbers

void show(const CCharClassZetaAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, its.m_counts, its.m_is_fire, its.m_is_burst);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    std::printf(" %x %x\n", its.m_surfaces, its.m_on_wall);
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far})
            std::printf(" %x", bits(value));
        std::printf(" %x %d %d %d\n", one.m_player_is, one.m_enabled, one.m_looks_to_target, one.m_looks_away);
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
    samus.entity = ball.entity = player;
    auto& body = *new Collider;
    auto& ground = *new Collider;
    body.m_bounds_are_old = false;
    // An animation part that has the leap's actions and tells what it begins.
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
    for (const char* const each : {"jump", "jump2run", "jumpturn", "attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter"}) add_action(each);
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = &entity, tree.m_animated.push_back(&node), tree.m144 = &node;
    auto named = std::make_unique<AnimationTree::Named>();
    named->nodes.push_back(&node), named->name = set->name;
    tree.m_named.push_back(std::move(named));
    animation.entity = &entity, animation.m_tree = &tree, animation.m_actions = &group;
    entity.on = player->on = true, entity.waits_for_group = false;
    Creature* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->attacks),
                                           static_cast<CComponent*>(&now->holds)})
                each->entity = &entity;
            now->navigation.pre_begin_play();
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            now->ai.m_bite.m_entity = now->ai.m_jump.m_entity = &entity;
            now->ai.m1A0 = now->ai.m_reached = true, now->ai.m_on_screen_for = 5;
        } else if (what == "settings") {
            now->settings.m_short_distance = 300, now->settings.m_long_distance = 600;
            show(now->settings.m_bite), show(now->settings.m_jump);
            std::printf("'%s' '%s'\n", now->settings.m_bite.m_longer.c_str(), now->settings.m_bite.m_shorter.c_str());
        } else if (what == "stands") {
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            entity.place.take_matrix(at);
            body.m_place = at;
            Bounds2& arena = now->ai.m_arena;
            arena.least.x = words.real(), arena.least.y = words.real(), arena.most.x = words.real(), arena.most.y = words.real();
            now->moves.look = words.three();
            body.m_bounds.least.x = words.real(), body.m_bounds.most.x = words.real();
            now->moves.has(words.next() ? &body : nullptr);
        } else if (what == "her") {
            const bool is_ball = words.next();
            CPlayerMovement& hers = is_ball ? static_cast<CPlayerMovement&>(ball) : samus;
            for (const Way each : {Way::kMovement, Way::kPlayerMovement}) player->ways[size_t(each)] = &hers;
            player->ways[size_t(Way::kSamusMovement)] = is_ball ? nullptr : &samus, player->ways[size_t(Way::kMorphBallMovement)] = is_ball ? &ball : nullptr;
            const float x = words.real(), y = words.real();
            player->place.put_at({x, y, 0});
            hers.real_speed.x = words.real(), hers.real_speed.y = words.real();
            hers.in_air = words.next(), hers.seconds_in_air = words.real();
            samus.space_jumps = int32_t(words.next());
            const uint32_t tags = words.next();
            her_tags.clear();
            if (tags & 1) her_tags.insert("Spin Jump");
            if (tags & 2) her_tags.insert("Hang");
            hers.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            hers.kept_touch.m_contact.m_toward.y = words.real(), hers.kept_touch.m_contact.m_at.y = words.real();
        } else if (what == "may") {
            const uint32_t which = words.next();
            CCharClassZetaAttack& its = now->its(which);
            its.m_surfaces = words.next(), its.m_on_wall = words.next();
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            asked.m_near = words.real(), asked.m_far = words.real();
            its.m_most_distance = words.real();
            game_entities().m_player = EntityHandle(player);
            entity.ways[size_t(Way::kGrab)] = &now->holds;
            now->holds.m_free_seconds = words.real();
            std::printf("may %u %d\n", which, now->attack(which)->may_be_chosen(asked, 0));
            entity.ways[size_t(Way::kGrab)] = nullptr;
        } else if (what == "bite") {
            now->ai.m_last_bite = StringId(words.text().c_str());
            now->settings.m_bite.m_longer = StringId(words.text().c_str()), now->settings.m_bite.m_shorter = StringId(words.text().c_str());
            drawn = {int32_t(words.next())};
            std::printf("begins with '%s'\n", now->ai.m_bite.CAttack::action(entity).c_str());
        } else if (what == "begun") {
            const uint32_t which = words.next();
            now->ai.m_last_bite = StringId(words.text().c_str());
            node.m_playing.m28 = set->find(StringId(words.text().c_str()), 0);
            now->moves.surface = now->moves.surface_before = CZetaMovement::Surface(words.next());
            now->ai.m_attacks_here = int32_t(words.next());
            now->its(which).m_counts = words.next();
            now->ai.attack_begun(*now->attack(which));
            std::printf("last '%s' %d %d\n", now->ai.m_last_bite.c_str(), int(now->ai.m_surface), now->ai.m_attacks_here);
        } else if (what == "leaps") {
            now->settings.m_jump.m_action = StringId(words.text().c_str());
            now->ai.m_jump.begins();
            if (now->ai.m_jump.m_listened.get()) std::puts("listens"), animation.stop_listening(now->ai.m_jump), now->ai.m_jump.m_listened.clear();
        } else if (what == "ended") {
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            now->moves.surface = now->moves.surface_before = CZetaMovement::Surface(words.next());
            now->ai.m_attacks_here = int32_t(words.next());
            game_entities().m_player = EntityHandle(words.next() ? player : nullptr);
            drawn = {int32_t(words.next())};
            node.m_playing.m28 = nullptr, node.m_playing.m10 = 0;
            now->navigation.order(NavigationOrder{}, true);
            const bool stays = now->ai.m_jump.action_ended(ended);
            if (std::exchange(node.begins, false)) std::printf(" %d\n", int(node.m_playing.m10 * 30 + 0.5f));
            if (const auto* const stands = dynamic_cast<const StandingMode*>(now->navigation.mode()); stands && stands->m_order.look && stands->m_to_stand.how_much)
                std::printf("goes %x %x %x %x\n", bits(stands->m_order.look->x), bits(stands->m_order.look->y), bits(stands->m_order.look->z), bits(*stands->m_to_stand.how_much));
            std::printf("stays %d %d %d drawn %zu\n", stays, int(now->ai.m_surface), now->ai.m_attacks_here, 1 - drawn.size());
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
