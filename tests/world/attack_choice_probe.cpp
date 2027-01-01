// Whether an attack of a creature may begin, and the nodes that ask for it, on the requests of tests/world/attack_choice.py, which has the original's side. stdin: a command to a line;
// stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/behavior/behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/attack_turns.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/samus_movement.h"
#include "seen_near.h"

using namespace msr;
using namespace msr::game;

namespace {

std::set<std::string> tags[2];                       // the creature's, and its target's
const CEntity* first = nullptr;
ActionCall::Span ignores;                            // its "Ignore Attack", with what it may say
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

bool may = false, plays = false;
struct Part : CAIAttackComponent {
    bool may_start(const StringId& action, uint32_t flags) const override { return std::printf("may '%s' %x\n", action.c_str(), flags), may; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool keeps, int32_t frame) override {
        std::printf("start '%s' %x %x %d %d\n", action.c_str(), bits(seconds), flags, keeps, frame);
        return plays;
    }
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() {
        std::string its;
        line >> its;
        for (char& c : its) c = c == '~' ? ' ' : c;
        return its == "-" ? "" : its;
    }
    StringId name() { return StringId(text().c_str()); }
    String string() { return String(text().c_str()); }
};

struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

// What one creature has; the settings belong to it.
struct Creature {
    CCharClassBehaviorTreeAIComponent ai_settings;
    CBehaviorTreeAIComponent ai;
    static constexpr int kAttacks = 4;
    CCharClassAttack settings[kAttacks];
    CAttack attacks[kAttacks];
    Part part;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string_view(tag) == "Ignore Attack" ? &ignores : nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return tags[&entity != first].contains(tag); }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    CInterpolationComponent seen;
    first = &entity;
    CAnimationComponent animation, her_animation;
    CEnemyMovement moves;
    CSamusMovement her_moves;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end
    Node& node = *new Node;
    Action& action = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &action;
    tree.m_animated.push_back(&node);
    animation.m_tree = &tree;
    Collider usual[2], by_action[2];
    moves.entity = &entity, her_moves.entity = &hers;
    const Handle<Collider> floor(new Collider);
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            now = std::make_unique<Creature>();
            now->ai.take_settings(&now->ai_settings, false);
            now->ai.entity = now->part.entity = &entity;
            attack_turns().m_members.clear();
            for (int i = 0; i < Creature::kAttacks; ++i) {
                now->attacks[i].m_entity = &entity;
                now->attacks[i].take_settings(&now->settings[i]);
                now->ai.m_attacks.append(&now->attacks[i]);
            }
        } else if (what == "attack") {
            CCharClassAttack& its = now->settings[words.next()];
            for (const CAttackPreset* const each : its.m_presets) delete each;
            its.m_presets.clear();
            its.m_name = words.name(), its.m_action = words.name();
            its.m_flying = CCharClassAttack::Flying(words.next()), its.m_on_screen = words.next(), its.m_on_screen_for = words.real(), its.m_after_begin = words.real();
            its.m_target_is = words.next(), its.m_after_pause = words.next(), its.m_reaches_target = words.next();
            for (float* const each : {&its.m_after_2C4, &its.m_near_enough, &its.m_after_2C8, &its.m_after_2CC, &its.m_electrified_for, &its.m_most_height, &its.m_least_distance, &its.m_most_distance})
                *each = words.real();
        } else if (what == "preset") {
            CCharClassAttack& its = now->settings[words.next()];
            auto& preset = static_cast<CAttackPreset_Default&>(its.add_preset(std::make_unique<CAttackPreset_Default>()));
            preset.m_enabled = words.next(), preset.m_least_pause = words.real(), preset.m_most_pause = words.real(), preset.m_again_after = words.real();
            preset.m_player_is = words.next(), preset.m_minds_distance = words.next();
            for (float* const each : {&preset.m_near, &preset.m_medium, &preset.m_far, &preset.m_abused_near, &preset.m_abused_medium, &preset.m_abused_far}) *each = words.real();
            preset.m_looks_to_target = words.next(), preset.m_looks_away = words.next(), preset.m_abuse_time = words.real();
        } else if (what == "ai") {
            CAIComponent& ai = now->ai;
            ai.m_forced_attack = words.name();
            const uint32_t chosen = words.next();
            ai.m_chosen = chosen ? &now->attacks[chosen - 1] : nullptr;
            now->ai_settings.m_follows = CCharClassAIComponent::Follows(words.next());
            ai.m_reached = words.next(), ai.m198 = words.real(), ai.m1A0 = words.next(), ai.m1A4 = words.real(), ai.m_preset = int32_t(words.next());
            for (float* const each : {&ai.m2C4, &ai.m2C8, &ai.m2CC, &ai.m_electrified_for, &ai.m_on_screen_for}) *each = words.real();
            ai.m_forced_preset = int32_t(words.next()), ai.m_no_attacks = words.next(), ai.m8C4 = words.real(), ai.m8C8 = words.next();
        } else if (what == "around") {
            const uint32_t how = words.next();
            entity.ways = {}, hers.ways = {};
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, hers.ways[size_t(Way::kAnimation)] = &her_animation;
            if (how & 1) entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &moves;
            if (how & 2) entity.ways[size_t(Way::kAIAttack)] = &now->part;
            if (how & 4) hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = hers.ways[size_t(Way::kSamusMovement)] = &her_moves;
            game_entities().m_player = EntityHandle(how & 8 ? &hers : nullptr);
            her_moves.in_air = how & 16;
            her_moves.kept_touch.m_collider = how & 32 ? floor : Handle<Collider>();
            moves.shows = uint8_t(words.next()), may = words.next(), plays = words.next();
            now->part.mD8 = words.real(), now->part.mDC = words.real(), g_game->m_game_time = words.real();
            entity.mC0 = words.real(), hers.mC0 = words.real();
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            her_moves.kept_touch.m_contact.m_normal = words.vector();
            entity.place.take_angles({0, words.real(), 0});
            put_seen_near(entity, seen);
        } else if (what == "ground") {
            GroundPath& path = now->ai.m_path;
            path.clear();
            path.m_closed = words.next();
            const uint32_t which = words.next(), notes = words.next();
            action.notes[1].clear();
            if (notes >= 2) action.notes[1].emplace_back().kind = 4;
            if (notes == 1 || notes == 2) action.notes[1].emplace_back().kind = 0x93;
            moves.look = words.vector();
            for (int i = 0; i < 2; ++i) {
                CCharacterMovement& its = i ? static_cast<CCharacterMovement&>(her_moves) : moves;
                auto box = std::make_unique<BoxShape>();
                box->m_least.x = words.real(), box->m_least.y = words.real(), box->m_most.x = words.real(), box->m_most.y = words.real();
                const bool by = which >> i & 1;
                its.m_usual = &usual[i], its.m_by_action = by ? &by_action[i] : nullptr;
                usual[i].m_shape.reset();
                (by ? by_action : usual)[i].m_shape = std::move(box);
            }
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "target") {
            bool reached = false, there = false;
            int32_t line = 0;
            now->ai.look_for_target(&reached, &there, &line);
            std::printf("reached %d there %d line %x\n", reached, there, uint32_t(line));
        } else if (what == "tags") {
            for (std::set<std::string>& its : tags) {
                its.clear();
                std::istringstream names(words.text());
                for (std::string each; std::getline(names, each, ',');) its.insert(each);
            }
            const int which = words.next();
            ignores.arguments = which ? std::make_unique<NamedValues>() : nullptr;
            if (which) ignores.arguments->set(StringId("KeepApplyingAfterAnimationIsFinished").hash(), which == 1);
            node.m_playing.m10 = crt::canonical(action.seconds + (words.next() ? 0.0f : 1.0f));
        } else if (what == "values") {
            const std::string text = words.text();
            now->ai_settings.m_crazy_end_action = words.name();
            if (!text.empty()) now->ai.m_values.set(CAIComponent::section(), StringId("sAttack"), String(text.c_str()));
        } else if (what == "remember") {
            g_game->m_game_time = words.real();
            now->ai.remember(now->attacks[words.next()]);
            const List<AttackDone>& done = now->ai.m_done;
            for (uint32_t i = done.size(); i--;) std::printf("%d:%x%s", int(done.begin()[i].m_attack - now->attacks), bits(done.begin()[i].m_at), i ? " " : "\n");
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = words.real(), asked.m_near = words.real();
            const uint32_t kind = words.next();
            asked.m_class = kind == 0 ? nullptr : kind == 1 ? &CAttack::s_class : &CCharClassAttack::s_class;
            asked.m_minds_look = words.next(), asked.m_disabled_too = words.next();
            std::printf("may %d\n", now->attacks[0].may_be_chosen(asked, int32_t(words.next())));
        } else if (what == "turns") {
            now->ai_settings.m_short_distance = words.real(), now->ai_settings.m_long_distance = words.real();
            for (CEntity* const each : {&entity, &hers}) {
                if (words.next()) attack_turns().join(*each);
                else attack_turns().leave(*each);
                const float away = words.real();
                for (AttackTurns::Member& member : attack_turns().m_members)
                    if (member.m_own.get() == each) member.m_distance = away;
            }
            for (const CEntity* const each : {&entity, &hers}) std::printf("off %x\n", bits(attack_turns().distance_of(*each)));
        } else if (what == "choose") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = words.real(), asked.m_near = words.real(), asked.m_abused = words.next();
            const bool by_distance = words.next();
            crt::seed_random(words.next());
            const CAttack* const its = now->ai.choose_attack(asked, by_distance);
            std::printf("chosen %s of ", its ? std::to_string(its - now->attacks).c_str() : "-");
            for (const CAttack* const each : asked.m_may) std::printf("%d", int(each - now->attacks));
            std::puts(asked.m_may.empty() ? "-" : "");
        } else if (what == "random") {               // the first numbers after that seed
            crt::seed_random(words.next());
            for (int i = 0; i < 24; ++i) std::printf("%x\n", uint32_t(crt::random()));
        } else if (what == "pause") {
            const int32_t preset = int32_t(words.next());
            crt::seed_random(words.next());
            const float pause = now->attacks[0].pause_after(entity, preset);
            std::printf("pause %x\naction '%s'\n", bits(pause), now->attacks[0].action(entity).c_str());
        } else if (what == "can") {
            CCanAttackCondition node;
            node.m_entity = &entity, node.m_attack = words.string(), node.m_minds_turn = words.next(), node.m_any_distance = words.next(), node.m_takes_other = words.next();
            crt::seed_random(words.next());
            const bool holds = node.holds();
            std::printf("holds %d\n", holds);
        } else if (what == "chooses") {
            const uint32_t chosen = words.next();
            now->ai.m_chosen = chosen ? &now->attacks[chosen - 1] : nullptr;
        } else if (what == "waits") {
            const uint32_t chosen = words.next();
            now->ai.m_chosen = chosen ? &now->attacks[chosen - 1] : nullptr;
            now->ai.m_is_other = words.next(), now->ai.m_waited = words.real();
        } else if (what == "goes on") {
            now->part.m_attacks = words.next(), now->part.m_attack = nullptr;
            const float delta = words.real();
            crt::seed_random(words.next());
            now->ai.wait_for_attack(delta);
            std::printf("waits for %d %d %x next %x\n", now->ai.m_chosen ? int(now->ai.m_chosen - now->attacks) + 1 : 0, now->ai.m_is_other, bits(now->ai.m_waited), uint32_t(crt::random()));
        } else if (what == "cancel") {
            CCheckCancelAttackOrderAction node;
            node.m_entity = &entity, node.m_minds_look = words.next();
            const uint32_t at_play = words.next();
            now->part.m_attack = at_play ? &now->attacks[at_play - 1] : nullptr;
            std::printf("status %d\n", int(node.run(0)));
            std::printf("chosen %d\n", now->ai.m_chosen ? int(now->ai.m_chosen - now->attacks) + 1 : 0);
        } else if (what == "act") {
            CAttackAction node;
            node.m_entity = &entity, node.m_attack = words.string(), node.m_attack_name = words.name(), node.m_ends_it_first = words.next();
            const bool attacks = words.next();
            now->part.m_attacks = attacks;
            node.begin();
            now->part.m_attacks = attacks;
            std::printf("status %d\n", int(node.run(0)));
            now->part.m_attacks = attacks;
            std::printf("status %d\n", int(node.abort()));
            const CAttack *const its = now->part.m_attack, *const chosen = now->ai.m_chosen;
            std::printf("chosen %d\n", chosen ? int(chosen - now->attacks) + 1 : 0);
            std::printf("begun %d %d\n", node.m_begun, its ? int(its - now->attacks) + 1 : 0);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
