// The part that hurts, on the requests of tests/world/attack.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part and whose it
// is, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "seen_near.h"

using namespace msr;
using namespace msr::game;

namespace {

std::map<std::string, ActionCall::Span> tags, her_tags;   // of the actions at play
std::string may_play;                            // the only action there is
const CEntity* hers_is = nullptr;
HitResult comes_of_it{};
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Life : CLifeComponent {
    const CEntity* from = nullptr;
    const Collider *own = nullptr, *others = nullptr;
    HitResult hit(Hit& by) override {
        const Contact& at = by.m_contact;
        std::printf("hit %x %d %d%d%d%d%d %d %x", bits(by.m_damage), by.m_by == from, by.m_always_reacts, by.m_whatever, by.m_without_reaction, by.m_without_turn, by.m_turns_to_collider,
                    by.m_touched == others, by.m_edge);
        say(at.m_at), say(at.m_toward), say(at.m_normal);
        std::printf(" %x %x %d %d %x '%s' %d\n", bits(at.m_share), at.m_says, by.m_by_collider ? 1 + (by.m_by_collider != own) : 0, int(by.m_effect), by.m_kinds, by.m_damage_name.c_str(), by.m_strength);
        return comes_of_it;
    }
};
struct AI : CAIComponent {
    bool may = true;
    bool may_hurt() const override { return may; }
};
struct Part : CAttackComponent {
    void begins() override { std::puts("begins"), CAttackComponent::begins(); }
};
struct Told : CComponent {                       // a part that hears how it is turned
    void turned(const Vector3& angles) override { std::printf("faces"), say(angles), std::puts(""); }
};
struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("starts '%s' %x %x\n", action.name.c_str(), bits(seconds), flags); }
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() {
        std::string its;
        line >> its;
        for (char& c : its) c = c == '~' ? ' ' : c;
        return its == "-" ? "" : its;
    }
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity& entity, const char* tag) {
    auto& its = &entity == hers_is ? her_tags : tags;
    const auto found = entity.way(Way::kAnimation) ? its.find(tag) : its.end();
    return found == its.end() ? nullptr : &found->second;
}
bool msr::game::action_has(const CEntity& entity, const char* tag) { return action_tag(entity, tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) {
    std::printf("starts '%s' bf800000 %x %d\n", name, flags, frame);
    return may_play == name;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CTunableCharClassAttackComponent::s_tunable.autoad_default = 10.0f;
    CTunableCharClassAttackComponent::s_tunable.autoad_shockwave = 50.0f;
    CTunableCharClassAttackComponent::s_tunable.arachnus_default = -5.0f;
    CTunableCharClassAttackComponent::s_tunable.alpha_default = std::bit_cast<float>(0x7FC00000);
    CEntity entity, hers;
    CInterpolationComponent seen[2];
    hers_is = &hers;
    Life life;
    Collider theirs, *const own[2] = {new Collider, new Collider};   // the first is the part's of its creature
    life.from = &entity, life.own = own[0], life.others = &theirs;
    CCharClassAIComponent ai_settings;
    CCharClassComponent no_settings;                 // of another class
    AI ai;
    Told looks;
    CMovementComponent moves;
    moves.entity = &entity;
    CCollisionComponent body;
    body.m_rows.resize(1);
    body.m_rows[0].m_collider.reset(own[0]);
    CAnimationComponent her_animation, animation;
    animation.entity = &entity;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end
    AnimationTreeFile::Part of_node;
    of_node.name = StringId("Whole");
    Node& node = *new Node;
    node.m_part = &of_node, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
    tree.m_entity = &entity;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    animation.m_tree = &tree;
    CCharClassAttackComponent settings;
    std::unique_ptr<Part> part;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            part = std::make_unique<Part>();
            part->take_settings(&settings, false);
            part->entity = &entity;
            entity.place.take_angles({0, 0, 0}), entity.was_turned = false, moves.look = {0, 0, 0};
        } else if (what == "settings") {
            settings.m_damage = String(words.text().c_str());
            settings.m_source = {};
            settings.set_source(words.text().c_str());
            for (bool CCharClassAttackComponent::*const which : {&CCharClassAttackComponent::m_without_turn, &CCharClassAttackComponent::m_turns_to_collider,
                                                                 &CCharClassAttackComponent::m_without_reaction, &CCharClassAttackComponent::m_always_reacts})
                settings.*which = words.next();
            settings.m_effect = HitEffect(words.next());
            for (String CCharClassAttackComponent::*const which : {&CCharClassAttackComponent::m_down, &CCharClassAttackComponent::m_up, &CCharClassAttackComponent::m_front, &CCharClassAttackComponent::m_back})
                settings.*which = String(words.text().c_str());
        } else if (what == "around") {
            const uint32_t how = words.next();
            entity.ways = {}, hers.ways = {};
            entity.ways[size_t(Way::kModelUpdater)] = &looks;
            if (how & 1) entity.ways[size_t(Way::kAnimation)] = &animation;
            if (how & 2) hers.ways[size_t(Way::kAnimation)] = &her_animation;
            if (how & 4) hers.ways[size_t(Way::kLife)] = &life;
            if (how & 8) entity.ways[size_t(Way::kMovement)] = &moves;
            if (how & 16) entity.ways[size_t(Way::kAI)] = &ai;
            if (how & 32) entity.ways[size_t(Way::kCollision)] = &body;
            ai.may = how & 64;
            game_entities().m_player = how & 128 ? EntityHandle(&hers) : EntityHandle();
            ai.take_settings(how & 256 ? &ai_settings : &no_settings, false);
            ai.entity = &entity;
            ai_settings.m_same_from_both_sides = how & 512;
            life.m_state = CLifeComponent::State(words.next());
            ai_settings.m_crazy_end_action = StringId(words.text().c_str());
            body.m_rows[0].m_kind = StringId(words.text().c_str());
            entity.mC0 = words.real();
            entity.place.put_at(words.three());
            entity.place.take_angles(words.three());
            hers.place.put_at(words.three());
            put_seen_near(entity, seen[0]), put_seen_near(hers, seen[1]);
            moves.look.x = words.real();
            entity.was_turned = false;
            comes_of_it = HitResult(words.next());
            may_play = words.text();
            part->m_attacks = words.next(), part->m_has_hurt = words.next(), part->m_keeps = words.next(), part->m_turns = words.next();
            part->m_most_x = words.real(), part->m_least_x = words.real(), g_game->m_game_time = words.real();
            tags.clear(), her_tags.clear();
        } else if (what == "tag") {                  // whose, its name, and what it says: a name, i, f or s, and the value
            auto& its = (words.next() ? her_tags : tags)[words.text()];
            its.arguments = std::make_unique<NamedValues>();
            for (std::string name; !(name = words.text()).empty();) {
                if (words.text() == "i") its.arguments->set(name_hash(name.c_str()), int32_t(words.next()));
                else its.arguments->set(name_hash(name.c_str()), words.text().c_str());
            }
        } else if (what == "touched") {
            Touch touch;
            const uint32_t which = words.next();
            if (which) touch.m_collider = Handle<Collider>(own[which - 1]);
            touch.m_edge = words.next();
            touch.m_contact.m_at = words.three(), touch.m_contact.m_toward = words.three(), touch.m_contact.m_normal = words.three();
            touch.m_contact.m_share = words.real(), touch.m_contact.m_says = words.next();
            std::printf("answers %d\n", int(part->touched(hers, touch, &theirs, words.next())));
        } else if (what == "has_hurt") {
            std::printf("answers %d\n", part->has_hurt());
        } else if (what == "start") {
            const float seconds = words.real();
            const StringId name(words.text().c_str());
            const uint32_t flags = words.next(), keeps = words.next(), frame = words.next();
            {
                ActionGroup actions(StringId("Default"));
                auto* const set = new ActionSet(StringId("Whole"), 1, &actions);
                auto* const action = new Action(1);
                action->set = set, action->name = StringId(may_play.c_str()), action->seconds = 4, action->frames = 120;
                action->events.resize(121);
                set->actions.add(action->name, action), actions.sets.add(set->name, set);
                animation.m_actions = &actions, node.m_playing.m28 = nullptr;
                const bool may = part->may_start(name, flags);
                const bool starts = part->start_attack(seconds, name, flags, keeps, int32_t(frame));
                std::printf("answers %d %d %d\n", may, starts, starts ? node.m_playing.m14 : 0);
                animation.m_actions = nullptr, node.m_playing.m28 = nullptr;
            }
        } else if (what == "end") {
            part->end_attack();
        } else if (what == "renew") {
            part->renew();
        } else if (what == "call") {
            FunctionCall given;
            given.function = StringId("AnyEntityHittedOnCurrentCombo");
            const int32_t answer = part->call(given);
            uint8_t says = 0xFF;
            given.arguments.move_to(0), given.arguments.read(&says, 1);
            std::printf("answers %d %d\n", answer, says);
        }
        std::printf("part %d %d %d %x turned %d", part->m_attacks, part->m_has_hurt, part->m_keeps, bits(part->m_ended_at), entity.was_turned);
        say(entity.place.angles());
        std::printf(" look %x\n.\n", bits(moves.look.x));
        std::fflush(stdout);
    }
    entity.ways = {}, hers.ways = {};
    std::fflush(stdout);
    std::_Exit(0);
}
