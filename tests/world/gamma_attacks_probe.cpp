// A Gamma's attacks, on the requests of tests/world/gamma_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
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
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/class.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/grab_component.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

bool flies = false;
std::vector<int32_t> drawn;                          // what comes next of random numbers, the last first

struct Creature {
    CCharClassGammaAIComponent settings;
    CGammaAIComponent ai;
    CGammaMovement moves;
};

struct Pair {
    CAttack* attack;
    CCharClassAttack* its;
};
std::vector<Pair> pairs(Creature& of) {
    auto& ai = of.ai;
    auto& its = of.settings;
    return {{&ai.m_ram, &its.m_ram}, {&ai.m_sting, &its.m_sting}, {&ai.m_unblockable_sting, &its.m_unblockable_sting}, {&ai.m_electrify, &its.m_electrify}, {&ai.m_climb_attack, &its.m_climb_attack},
            {&ai.m_landing, &its.m_landing}, {&ai.m_takeoff, &its.m_takeoff}};
}

void words(std::initializer_list<float> all) {
    for (const float each : all) std::printf(" %x", bits(each));
}
void texts(const char* before, std::initializer_list<const StringId*> all) {
    std::printf("%s", before);
    for (const StringId* const each : all) std::printf(" '%s'", each->c_str());
}

void show(Creature& of) {
    for (const auto& [attack, its] : pairs(of)) {
        std::printf("'%s' '%s' '%s' %d %d %d %d", its->m_name.c_str(), its->m_action.c_str(), its->m_alike.c_str(), int(its->m_flying), its->m_on_screen, its->m_after_pause, its->m_reaches_target);
        words({its->m_on_screen_for, its->m_after_begin, std::bit_cast<float>(its->m_target_is), its->m_after_2C4, its->m_near_enough, its->m_after_2C8, its->m_after_2CC, its->m_electrified_for, its->m_after_fight_began,
               std::bit_cast<float>(its->m_left_out), its->m_most_height, its->m_least_distance, its->m_most_distance, its->m_after_hold});
        std::puts("");
        for (const CAttackPreset* const each : its->m_presets) {
            const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
            std::printf("preset");
            for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far}) std::printf(" %x", bits(value));
            std::printf(" %x %d %d %d\n", one.m_player_is, one.m_enabled, one.m_looks_to_target, one.m_looks_away);
        }
        if (const auto* const minds = dynamic_cast<const CCharClassGammaAttack*>(its))
            std::printf("minds %d %d %d %d %d\n", minds->m_minds_ice, minds->m_frozen, minds->m_target_on_floor, minds->m_not_before_landing, minds->m_not_before_takeoff);
    }
    const auto& ram = of.settings.m_ram;
    texts("ram", {&ram.m_turn, &ram.m_end, &ram.m_impact, &ram.m_shake, &ram.m_crazy_end, &ram.m_loop_end});
    words({ram.m_least_above, ram.m_most_above, ram.m_least_aside, ram.m_most_aside, ram.m_brakes_for, ram.m_warns_look.x, ram.m_warns_look.y, ram.m_warns_look.z, ram.m_speed, ram.m_speeds_up, ram.m_glides, ram.m_glides_for,
           ram.m_ends_after, ram.m_ends_after_impact, ram.m_ground_within, ram.m_bounce.x, ram.m_bounce.y, ram.m_bounce.z, ram.m_near});
    std::printf("\nsting"), words({of.settings.m_sting.m_not_after_hold}), texts("", {&of.settings.m_sting.m_longer, &of.settings.m_sting.m_shorter});
    const auto& floor = of.settings.m_electrify;
    std::printf("\nelectrify"), words({floor.m_scale, floor.m_color.x, floor.m_color.y, floor.m_color.z, floor.m_lasts, floor.m_not_before}), texts("", {&floor.m_end});
    std::printf("\nlanding"), words({of.settings.m_landing.m_least_height, of.settings.m_landing.m_ends_from}), texts("", {&of.settings.m_landing.m_end_near, &of.settings.m_landing.m_end_far});
    std::puts("");
}

struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

std::unique_ptr<Collider> circle(float x, float radius) {
    auto made = std::make_unique<Collider>();
    auto shape = std::make_unique<CircleShape>();
    shape->m_middle = {x, 0}, shape->m_radius = radius;
    shape->m_place = made->m_place = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    made->m_shape = std::move(shape);
    return made;
}

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) { return flies && std::string(tag) == "Flying"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), true; }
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
    auto* const hers = new CSamusMovement;
    hers->m_hittable = circle(0, 40).release();
    player->ways[size_t(Way::kMovement)] = player->ways[size_t(Way::kPlayerMovement)] = hers;
    game_entities().m_player = EntityHandle(player);
    CCollisionComponent& colliders = *new CCollisionComponent;
    auto& row = colliders.m_rows.emplace_back();
    row.m_name = StringId("electrify"), row.m_goes_along = false;
    CAnimationComponent& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action& playing = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &playing;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    animation.entity = &entity, animation.m_tree = &tree;
    Creature* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            now->settings.set_defaults();
            now->ai.take_settings(&now->settings, false);
            now->ai.entity = now->moves.entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kCollision)] = &colliders;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Pair& each : pairs(*now)) each.attack->m_entity = &entity;
        } else if (what == "settings") {
            auto& its = now->settings;
            its.m_is_evolved = in.next();
            for (float* const each : {&its.m_least_pause_flying, &its.m_most_pause_flying, &its.m_least_pause, &its.m_most_pause, &its.m_electrifies_for, &its.m_ram_speed, &its.m_ram_speeds_up, &its.m_ram_crazy_for, &its.m_ram_crazy_of_wall_for})
                *each = in.real();
            its.m_short_distance = 300, its.m_long_distance = 600;
            its.add_attacks();
            show(*now);
        } else if (what == "chances") {
            for (const Pair& each : pairs(*now)) each.its->m_alike = StringId(in.text().c_str());
            for (const Pair& each : pairs(*now)) {
                auto& preset = dynamic_cast<CAttackPreset_Default&>(*each.its->m_presets.begin()[0]);
                preset.m_near = preset.m_medium = preset.m_far = in.real();
            }
        } else if (what == "made") {
            now->ai.remember(*pairs(*now)[in.next()].attack);
        } else if (what == "order") {
            const uint32_t mask = in.next();
            drawn = {int32_t(in.next())};
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            const std::vector<Pair> all = pairs(*now);
            for (uint32_t i = 0; i < all.size(); ++i)
                if (mask >> i & 1) asked.m_may.append(all[i].attack);
            now->ai.order_attacks(asked, 0, false);
            std::string order;
            for (const CAttack* const each : asked.m_may) order += char('0' + (std::ranges::find(all, each, &Pair::attack) - all.begin()));
            std::printf("order %s of %u drawn %zu\n", order.empty() ? "-" : order.c_str(), asked.m_may.size(), 1 - drawn.size());
        } else if (what == "begun") {
            const uint32_t which = in.next();
            now->ai.m_last_sting = StringId(in.text().c_str());
            playing.name = StringId(in.text().c_str());
            now->ai.attack_begun(*pairs(*now)[which].attack);
            std::printf("last '%s'\n", now->ai.m_last_sting.c_str());
        } else if (what == "sting") {
            auto& its = now->settings.m_sting;
            now->ai.m_last_sting = StringId(in.text().c_str());
            its.m_longer = StringId(in.text().c_str()), its.m_shorter = StringId(in.text().c_str());
            drawn = {int32_t(in.next())};
            std::printf("begins with '%s'\n", now->ai.m_sting.CAttack::action(entity).c_str());
        } else if (what == "may") {
            auto& ai = now->ai;
            const uint32_t which = in.next(), flags = in.next();
            const auto flag = [flags](uint32_t i) { return bool(flags >> i & 1); };
            ai.m_is_frozen = flag(0), ai.m_begins_to_thaw = flag(1), ai.m_wants_to_land = flag(2), ai.m_wants_to_take_off = flag(3), ai.m1A0 = flag(4), ai.m_reached = flag(5), now->moves.in_air = flag(6), flies = flag(7);
            const Pair its = pairs(*now)[which];
            ai.m_forced_attack = flag(8) ? its.its->m_name : StringId("");
            ai.m_target_over_floor = flag(9);
            ai.m1A4 = 0, ai.m_on_screen_for = 5;
            row.m_collider = circle(flag(11) ? 0.0f : 500.0f, 50);
            CGrabComponent grab;
            const uint32_t held = in.next();
            entity.ways[size_t(Way::kGrab)] = held ? &grab : nullptr;
            grab.m_free_seconds = in.real();
            if (held > 1) grab.m_holder = EntityHandle(&entity);
            now->moves.seconds_not_flying = in.real();
            now->settings.m_sting.m_not_after_hold = in.real();
            now->moves.look = {in.real(), 0, 0};
            const float x = in.real(), her_x = in.real(), her_y = in.real();
            entity.place.put_at({x, 0, 0}), player->place.put_at({her_x, her_y, 0});
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &ai.m_done, asked.m_minds_look = flag(10);
            ai.m_ram.m_its_own = nullptr;            // so that its way counts as free
            std::printf("may %u %d\n", which, its.attack->may_be_chosen(asked, 0));
            entity.ways[size_t(Way::kGrab)] = nullptr;
        } else if (what == "electric") {
            auto& floor = now->ai.m_electrify;
            const bool begins = in.next();
            now->ai.m_is_frozen = in.next(), floor.m_is_on = in.next(), floor.m_on_for = in.real();
            now->settings.m_electrify.m_lasts = in.real();
            if (begins) floor.begins();
            floor.step(in.real());
            std::printf("on %d for %x taken %d\n", floor.m_is_on, bits(floor.m_on_for), std::exchange(shared_effects().m_electric_ground.m_taken, false));
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
