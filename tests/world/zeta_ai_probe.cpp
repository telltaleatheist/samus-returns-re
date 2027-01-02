// A Zeta's AI and movement, on the requests of tests/world/zeta_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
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
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/samus_movement.h"
#include "game/world/zeta_ai.h"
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
    NamedValues& add(const char* tag) {
        ActionCall& call = action.calls.emplace_back();
        call.name = StringId(tag), call.whole = true;
        call.spans.resize(1);
        call.spans[0].arguments = std::make_unique<NamedValues>();
        return *call.spans[0].arguments;
    }
};

struct Ai : CZetaAIComponent {
    using CZetaAIComponent::preset_changed;
};

struct Creature {
    CCharClassZetaAIComponent settings;
    Ai ai;
    CCharClassZetaMovement moves_settings;
    CZetaMovement moves;
    CAIAttackComponent attacks;
};

bool starts = true;

constexpr const char* kValues[] = {"fGroundToCeilProb", "fCeilToGroundProb", "fFloorWallCeilProb", "fCeilWallCeilProb", "iGroundMinAttacks", "iGroundMaxAttacks", "fGroundKeepAttackingProb", "iWallMinAttacks",
                                   "iWallMaxAttacks", "fWallKeepAttackingProb", "iCeilMinAttacks", "iCeilMaxAttacks", "fCeilKeepAttackingProb"};

void show_on(const Creature& of) {
    std::printf("on %x %x %x %x %x %x %x\n", uint32_t(of.moves.surface_before), uint32_t(of.moves.surface), bits(of.moves.off_floor_for), uint32_t(of.ai.m_surface), uint32_t(of.ai.m_attacks_here),
                bits(of.ai.m_since_attack_here), uint32_t(of.ai.m810));
}

void show(Creature& of) {
    show_on(of);
    std::printf("means %x %x\nvalues", uint32_t(of.ai.m_means), bits(of.ai.m_means_for));
    for (const char* const each : kValues) {
        int32_t whole = 0;
        float real = 0;
        if (each[0] == 'i') of.ai.m_values.get(CAIComponent::section(), StringId(each), &whole);
        else of.ai.m_values.get(CAIComponent::section(), StringId(each), &real);
        std::printf(" %x", each[0] == 'i' ? uint32_t(whole) : bits(real));
    }
    std::puts("");
}

void show(const char* what, const Vector3& its) { std::printf("%s %x %x %x\n", what, bits(its.x), bits(its.y), bits(its.z)); }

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
bool msr::game::names_action(NamedValues& arguments, StringId* name) {
    String text;
    if (!arguments.get(name_hash("Action"), &text)) return false;
    return *name = StringId(text.c_str()), true;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    const AnimationTreeFile file(StringId("none"));
    CEntity entity;
    auto* const player = new CEntity;
    CSamusMovement samus;
    CMorphBallMovement ball;
    samus.entity = ball.entity = player;
    CCollisionComponent colliders;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    Collider other;
    std::unique_ptr<Creature> now;
    std::unique_ptr<Says> its_says, her_says;
    uint32_t tags = 0;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {}, player->ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults(), now->settings.after_reading();
            StringId* const names[] = {&now->moves_settings.walking_relax, &now->moves_settings.walking_front, &now->moves_settings.walking_back, &now->moves_settings.walking_front_begins,
                                       &now->moves_settings.walking_back_begins, &now->moves_settings.walking_front_ends, &now->moves_settings.walking_back_ends};
            for (size_t i = 0; i < std::size(names); ++i) *names[i] = StringId(("walk" + std::to_string(i)).c_str());
            now->ai.take_settings(&now->settings, false), now->moves.take_settings(&now->moves_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->attacks)}) each->entity = &entity;
            its_says = std::make_unique<Says>(file), her_says = std::make_unique<Says>(file);
            entity.ways[size_t(Way::kAI)] = &now->ai;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            entity.ways[size_t(Way::kAnimation)] = &its_says->part, player->ways[size_t(Way::kAnimation)] = &her_says->part;
        } else if (what == "place") {
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            entity.place.take_matrix(at);
            now->ai.m_arena.least.x = words.real(), now->ai.m_arena.least.y = words.real(), now->ai.m_arena.most.x = words.real(), now->ai.m_arena.most.y = words.real();
        } else if (what == "says") {
            const uint32_t surface = words.next(), over_to = words.next(), snaps = words.next();
            const int32_t gravity = int32_t(words.next());
            const std::string fall = words.text();
            its_says->node.m_playing.m10 = words.next() ? 1.0f : 0.5f;
            tags = words.next();
            its_says->action.calls.clear();
            for (const char* const each : {"Flying", "Ignore Gravity", "Ignore Attack"})
                if (const uint32_t bit = each[0] == 'F' ? 1 : each[7] == 'G' ? 2 : 4; tags & bit) its_says->add(each);
            if (tags & 8) {
                NamedValues& its = its_says->add("Zeta Surface Type");
                if (surface != 9) its.set(name_hash("SurfaceType"), int32_t(surface));
                if (over_to != 9) its.set(name_hash("TransitionToSurfaceType"), int32_t(over_to));
                if (snaps < 2) its.set(name_hash("SnapToSurface"), snaps == 1);
            }
            if (tags & 16) {
                NamedValues& its = its_says->add("Tweak Gravity");
                if (tags & 32) its.set(name_hash("Gravity"), gravity);
                else its.set(name_hash("Gravity"), std::bit_cast<float>(gravity));
            }
            if (fall != "-") its_says->add("Tweak Fall End Action").set(name_hash("Action"), fall.c_str());
        } else if (what == "moves") {
            CZetaMovement& moves = now->moves;
            const Vector3 look = words.three(), angles = words.three();
            moves.gravity = words.real();
            const float delta = words.real();
            std::printf("stands %d\nstands %d\n", int(moves.surface_now()), int(moves.on_wall()));
            show("down", moves.down());
            std::printf("turns '%s'\n", now->settings.turn_action(entity).c_str());
            if (moves.surface_now() != CZetaMovement::Surface::kNone) {
                const WalkingActions names = now->moves_settings.walking_actions(entity);
                std::printf("walks");
                for (const StringId* const each : {names.relax, names.front, names.back, names.front_begins, names.back_begins, names.front_ends, names.back_ends}) std::printf(" '%s'", each->c_str());
                std::puts("");
            }
            moves.look = look, moves.added = {0, 3, 0};
            moves.add_gravity();
            show("added", moves.added);
            show("angles", moves.looking_angles(angles));
            StepFrame frame{};
            frame.to.put_at(words.three());
            moves.find_ground_height(frame);
            show("place", frame.to.place());
            const ActionAsked asked = moves.fall_end();
            std::printf("falls '%s' %d\n", asked.name.c_str(), asked.frame);
            moves.find_surface(delta);
            show_on(*now);
        } else if (what == "factors") {
            now->settings.m_is_evolved = words.next();
            g_time_speed = words.real();
            for (MetroidFactors* const all : {static_cast<MetroidFactors*>(&CTunableCharClassZetaAIComponent::s_tunable), static_cast<MetroidFactors*>(&CTunableCharClassZetaEvolvedAIComponent::s_tunable)}) {
                float* const first = &all->core_wave_beam_boost;
                for (uint32_t i = 0; i < 30; ++i) first[i] = words.real();
            }
        } else if (what == "hit") {
            const std::string part = words.text(), by = words.text();
            entity.ways[size_t(Way::kCollision)] = part == "-" ? nullptr : &colliders;
            colliders.m_rows[0].m_kind = StringId(part.c_str());
            now->ai.m_fights = true;
            Collider its_own;
            its_own.m_name = StringId(by.c_str());
            Hit hit;
            hit.m_by_collider = by == "-" ? nullptr : &its_own;
            hit.m_kinds = words.next();
            hit.m_touched = !words.next() ? nullptr : part == "other" ? &other : colliders.m_rows[0].m_collider.get();
            hit.m_damage = words.real();
            CGrabComponent grab;
            const uint32_t held = words.next();
            if (held) entity.ways[size_t(Way::kGrab)] = &grab;
            if (held > 1) (held == 2 ? grab.m_holder : grab.m_target) = EntityHandle(&entity);
            now->settings.m_electrified_reaction = ElectrifiedReaction(words.next());
            std::printf("ignores %d\narmor %d\n", now->settings.ignores(entity, hit), int(now->settings.reaction_to_armor(hit)));
            const HitResult answer = now->ai.met_hit(hit);
            entity.ways[size_t(Way::kGrab)] = nullptr;
            std::printf("hit %d %x\n", int(answer), bits(hit.m_damage));
        } else if (what == "box") {
            entity.mCC = words.three(), entity.mD8 = words.real();
            const Bounds3 box = now->settings.fight_box(entity);
            std::printf("box %x %x %x %x %x %x\n", bits(box.least.x), bits(box.least.y), bits(box.least.z), bits(box.most.x), bits(box.most.y), bits(box.most.z));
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
            now->ai.m810 = int32_t(words.next());
            player->place.put_at({words.real(), 0, 0});
            now->moves.look = {words.real(), 0, 0};
            now->attacks.m_attacks = words.next(), starts = words.next();
            const uint32_t hers = words.next();
            her_says->action.calls.clear();
            if (hers & 1) her_says->add("Spin Jump");
            if (hers & 2) her_says->add("Hang");
        } else if (what == "is") {
            now->ai.m_ignored = words.next(), now->ai.m_placeholder = words.next();
            now->ai.m_attacks_here = int32_t(words.next());
            now->moves.off_floor_for = words.real(), now->ai.m_means_for = words.real();
        } else if (what == "step") {
            const float delta = words.real();
            now->moves.find_surface(delta);
            now->ai.step(delta);
            show(*now);
        } else {
            if (what == "renew") now->ai.renew();
            else if (what == "preset") now->ai.preset_changed();
            else if (what == "held") now->ai.hold_ends();
            else now->ai.attack_ended(nullptr);
            show(*now);
            std::printf("tells %d\n", now->ai.m_tells_point);
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
