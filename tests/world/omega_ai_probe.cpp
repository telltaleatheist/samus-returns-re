// An Omega's AI, on the requests of tests/world/omega_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/behavior/omega_behaviors.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/omega_ai.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/zeta_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() { std::string its; return line >> its, its; }
};

// An animation part whose one action says what it is told to.
struct Says {
    ActionGroup group{StringId("Default")};
    ActionSet set{StringId("FullBody"), 1, &group};
    Action action{1};
    CAnimatedNode node;
    CAnimationComponent part;

    explicit Says(const AnimationTreeFile& file) {
        action.set = &set, action.seconds = 1;
        node.m_runs = true, node.m_playing.m28 = &action;
        part.m_tree = new AnimationTree(file);
        part.m_tree->m_animated.push_back(&node);
    }
    void add(const char* tag) {
        ActionCall& call = action.calls.emplace_back();
        call.name = StringId(tag), call.whole = true;
        call.spans.resize(1);
        call.spans[0].arguments = std::make_unique<NamedValues>();
    }
};

struct Creature {
    CCharClassOmegaAIComponent settings;
    COmegaAIComponent ai;
    CCharClassEnemyMovement moves_settings;
    CEnemyMovement moves;
    CAIAttackComponent attacks;
};

bool starts = true;

void show(const COmegaAIComponent& ai, bool ends = true) {
    std::printf("shell %d %x %x %d %d %x %d %x %d%s", ai.m_has_shell, bits(ai.m_without_shell_for), bits(ai.m_hurt_without_shell), ai.m_shell_recovers, ai.m_shell_recovered, bits(ai.m_shell_life), ai.m_shell_is_to_break,
                bits(ai.m_shell_flashes_for), ai.m810, ends ? "\n" : "");
}

}  // namespace

// In place of the game's, whose start would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity& entity, const char* tag) {
    const CAnimationComponent* const its = animation_of(entity);
    return its ? its->m_tree->tag(StringId(tag)) : nullptr;
}
bool msr::game::action_has(const CEntity& entity, const char* tag) { return action_tag(entity, tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), starts; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    const AnimationTreeFile file(StringId("none"));
    CEntity entity, bomb;
    auto* const player = new CEntity;
    CSamusMovement samus;
    CMorphBallMovement ball;
    CPlayerLifeComponent her_life;
    CPowerBombMovement bomb_moves;
    samus.entity = ball.entity = her_life.entity = player;
    bomb.ways[size_t(Way::kMovement)] = &bomb_moves, bomb_moves.entity = &bomb;
    CCollisionComponent colliders;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    Collider other;
    CCharClassAttack attack_settings;
    CAttack attack;
    attack.m_its = &attack_settings;
    std::unique_ptr<Creature> now;
    std::unique_ptr<Says> its_says, her_says;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {}, player->ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false), now->moves.take_settings(&now->moves_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->attacks)}) each->entity = &entity;
            its_says = std::make_unique<Says>(file), her_says = std::make_unique<Says>(file);
            entity.ways[size_t(Way::kAI)] = &now->ai;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            entity.ways[size_t(Way::kAnimation)] = &its_says->part, player->ways[size_t(Way::kAnimation)] = &her_says->part;
        } else if (what == "settings") {
            CCharClassOmegaAIComponent& its = now->settings;
            std::printf("numbers %x %x %x %d\n", bits(its.m_shell_recovers_after), bits(its.m_shell_recovers_at), bits(its.m_shell_life), its.m_is_evolved);
            its.m_shell_recovers_after = words.real(), its.m_shell_recovers_at = words.real(), its.m_shell_life = words.real();
            its.m_is_evolved = words.next(), its.m_follows = CCharClassAIComponent::Follows(words.next()), its.m_electrified_reaction = ElectrifiedReaction(words.next());
        } else if (what == "place") {
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            entity.place.take_matrix(at);
        } else if (what == "path") {
            GroundPath& path = now->ai.m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t count = words.next(); count; --count) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "factors") {
            g_time_speed = words.real();
            for (OmegaFactors* const all : {static_cast<OmegaFactors*>(&CTunableCharClassOmegaAIComponent::s_tunable), static_cast<OmegaFactors*>(&CTunableCharClassOmegaEvolvedAIComponent::s_tunable)}) {
                float* const first = &all->core_wave_beam_boost;
                for (uint32_t i = 0; i < 30; ++i) first[i] = words.real();
                float* const shell = &all->shell_wave_beam_boost;
                for (uint32_t i = 0; i < 16; ++i) shell[i] = words.real();
            }
        } else if (what == "says") {
            constexpr const char* kTags[] = {"Omega Ignore Impacts", "Omega Cant Break Dermoskeleton", "Omega Mouth Opened", "Can Be Staggered", "Ignore Attack", "Attack", "Turn"};
            starts = words.next();
            const uint32_t tags = words.next();
            its_says->action.calls.clear();
            for (size_t i = 0; i < std::size(kTags); ++i)
                if (tags >> i & 1) its_says->add(kTags[i]);
        } else if (what == "shell") {
            COmegaAIComponent& ai = now->ai;
            ai.m_has_shell = words.next(), ai.m_without_shell_for = words.real(), ai.m_hurt_without_shell = words.real(), ai.m_shell_recovers = words.next(), ai.m_shell_recovered = int32_t(words.next());
            ai.m_shell_life = words.real(), ai.m_shell_is_to_break = words.next(), ai.m_shell_flashes_for = words.real(), ai.m810 = int32_t(words.next());
        } else if (what == "hit") {
            const std::string part = words.text(), by = words.text(), pool = words.text();
            entity.ways[size_t(Way::kCollision)] = part == "-" ? nullptr : &colliders;
            colliders.m_rows[0].m_kind = StringId(part.c_str());
            now->ai.m_fights = true;
            Collider its_own;
            its_own.m_name = StringId(by.c_str());
            Hit hit;
            hit.m_by_collider = by == "-" ? nullptr : &its_own;
            if (pool != "-") hit.m_damage_name = StringId(pool.c_str());
            hit.m_kinds = words.next();
            hit.m_touched = !words.next() ? nullptr : part == "other" ? &other : colliders.m_rows[0].m_collider.get();
            hit.m_damage = words.real();
            CGrabComponent grab;
            const uint32_t held = words.next();
            if (held) entity.ways[size_t(Way::kGrab)] = &grab;
            if (held > 1) (held == 2 ? grab.m_holder : grab.m_target) = EntityHandle(&entity);
            CZetaAIComponent zeta;
            zeta.entity = &entity;
            std::printf("ignores %d\narmor %d\nheld %d\nheld zeta %d\n", now->settings.ignores(entity, hit), int(now->settings.reaction_to_armor(hit)), now->ai.may_be_held_by(hit), zeta.may_be_held_by(hit));
            const HitResult answer = now->ai.met_hit(hit);
            entity.ways[size_t(Way::kGrab)] = nullptr;
            std::printf("hit %d %x\n", int(answer), bits(hit.m_damage));
            now->ai.was_hurt(hit);
            show(now->ai);
        } else if (what == "event") {
            const auto kind = int16_t(words.next());
            const uint32_t how = words.next();
            NamedValues values;
            if (how < 2) values.set(name_hash("Active"), how == 1);
            else if (how == 2) values.set(name_hash("Actively"), true);
            else values.set(name_hash("Active"), int32_t(1));
            now->ai.happened(kind, &values);
            show(now->ai);
        } else if (what == "her") {
            const uint32_t kind = words.next();
            player->ways[size_t(Way::kSamusMovement)] = kind == 1 ? &samus : nullptr;
            player->ways[size_t(Way::kMorphBallMovement)] = kind == 2 ? &ball : nullptr;
            game_entities().m_player = kind ? EntityHandle(player) : EntityHandle();
            samus.in_air = words.next(), samus.space_jumps = int32_t(words.next());
            samus.spin_seconds = ball.spider_seconds = words.real();
            ball.moves_as = BallWay(words.next());
            ball.kept_touch.m_collider = {};
            if (words.next()) ball.kept_touch.m_collider = Handle<Collider>(&other);
            ball.kept_touch.m_contact.m_toward.y = words.real();
            const float x = words.real(), y = words.real();
            player->place.put_at({x, y, 0});
            now->moves.look = {words.real(), 0, 0};
            now->attacks.m_attacks = words.next();
            const uint32_t hers = words.next(), life = words.next();
            her_says->action.calls.clear();
            if (hers & 1) her_says->add("Spin Jump");
            if (hers & 2) her_says->add("Hang");
            player->ways[size_t(Way::kLife)] = life ? &her_life : nullptr;
            her_life.m_cannot_be_hurt = life == 2, her_life.m_not_hurt_for = life == 3 ? 1.0f : 0.0f;
        } else if (what == "renew") {
            now->ai.renew();
            for (uint32_t which; words.line >> std::hex >> which;) now->ai.set_stalactites(int32_t(which));
            show(now->ai, false);
            std::printf(" stalactites %d\n", now->ai.stalactites());
        } else if (what == "step") {
            now->ai.step(words.real());
            show(now->ai);
        } else if (what == "turn") {
            const std::string name = words.text();
            const float at = words.real();
            attack_settings.m_name = StringId(name.c_str());
            now->ai.m_done.clear();
            if (name != "-") now->ai.m_done.append({&attack, at});
            g_game->m_game_time = words.real();
            std::printf("turns %s\n", now->settings.turn_action(entity).c_str());
        } else if (what == "bomb") {
            g_game->m_power_bomb = words.next() ? Handle<CEntity>(&bomb) : Handle<CEntity>();
            bomb_moves.m_waited = words.real(), bomb_moves.m_farthest_reach = words.real();
            ActionGroup actions(StringId("Default"));   // the leaps that it has
            auto* const set = new ActionSet(StringId("FullBody"), 1, &actions);
            const uint32_t leaps_there = words.next();
            for (uint32_t i = 0; i < leaps_there; ++i) {
                auto* const leap = new Action(1);
                leap->set = set, leap->name = StringId(i ? "attackdodgepowerbomb3" : "attackdodgepowerbomb2"), leap->seconds = 1;
                set->actions.add(leap->name, leap);
            }
            actions.sets.add(set->name, set);
            AnimationTreeFile::Part whole;
            whole.name = StringId("FullBody");
            its_says->part.m_actions = &actions, its_says->part.entity = &entity, its_says->part.m_tree->m_entity = &entity, its_says->node.m_part = &whole, its_says->node.m_tree = its_says->part.m_tree;
            const float x = words.real(), y = words.real(), z = words.real();
            bomb.place.put_at({x, y, z});
            COmegaCanDodgePowerBombCondition asks;
            COmegaDodgePowerBombAction leaps;
            asks.m_entity = leaps.m_entity = &entity;
            std::printf("in danger %d\n", asks.holds());
            std::printf("leaps %d\n", int(leaps.run(0)));
            its_says->part.m_actions = nullptr;
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
