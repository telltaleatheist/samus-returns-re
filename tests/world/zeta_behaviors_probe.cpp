// A Zeta's nodes and what the Grapple Beam does to it, on the requests of tests/world/zeta_behaviors.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with
// a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/behavior_tree.h"
#include "game/behavior/boss_behaviors.h"
#include "game/behavior/zeta_behaviors.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"
#include "game/resource/model_file.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/samus_movement.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const char* what, const Vector3& its) { std::printf("%s %x %x %x\n", what, bits(its.x), bits(its.y), bits(its.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
    std::string text() { std::string its; return line >> its, its; }
};

struct Node : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %x %x\n", action.name.c_str(), bits(seconds), flags); }
};
struct Moves : CZetaMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return {}; }
    void is(State state) { m_state = state; }
};
// It notes that the tree it stands in goes on.
struct GoesOn : CBaseAction {
    BehaviorStatus run(float) override { return std::puts("its tree goes on"), BehaviorStatus::kRunning; }
};

// An animation of so many frames in which its first joint goes that far.
KeptAnimation* moving_by(uint32_t frames, const Vector3& way) {
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(float(frames)), file[4] = 1, file[5] = name_hash("DC_RootMotion");
    const float far[] = {way.x, way.y, way.z}, whole = float(frames);
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, 0.0f, far[axis] / whole, far[axis] / whole, whole, far[axis], far[axis] / whole, far[axis] / whole}) file.push_back(bits(value));
    }
    static std::vector<std::vector<uint32_t>> kept;  // these stay to the end
    kept.push_back(std::move(file));
    auto* const read = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = read;
    return made;
}

struct Creature {
    CCharClassZetaAIComponent settings;
    CZetaAIComponent ai;
    CCharClassZetaMovement moves_settings;
    Moves moves;
    Collider body;
    CAIAttackComponent attacks;
    CAINavigationComponent navigation;
    Life life;
    CAnimationComponent animation;
    Node node;
    ActionGroup group{StringId("Default")};
    ActionSet* set = new ActionSet(StringId("FullBody"), 1, &group);
    CEntity entity;
    CEntity* her = new CEntity;                      // it stays to the end
    CSamusMovement samus;
    CBehaviorTree tree;
    CIsGrappled grappled;
    CZetaIsOnSurfaceTypeCondition on_surface;
    CZetaNumAttacksOnCurrentSurfaceCondition number;
    CZetaTimeWithoutAttackingOnCurrentSurfaceCondition since;
    CZetaStoreAttackInitPosInBlcAction stores;
    CZetaWaitForTargetAction waits;
    CZetaClimbUpWallAction up;
    CZetaClimbDownWallAction down;
    CZetaTurnOnWallAction turns;
    GoesOn goes_on;

    Creature() {
        settings.set_defaults(), settings.after_reading();
        StringId* const names[] = {&moves_settings.walking_relax, &moves_settings.walking_front, &moves_settings.walking_back, &moves_settings.walking_front_begins, &moves_settings.walking_back_begins,
                                   &moves_settings.walking_front_ends, &moves_settings.walking_back_ends};
        for (size_t i = 0; i < std::size(names); ++i) *names[i] = StringId(("walk" + std::to_string(i)).c_str());
        ai.take_settings(&settings, false), moves.take_settings(&moves_settings, false);
        for (CComponent* const each : {static_cast<CComponent*>(&ai), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&attacks), static_cast<CComponent*>(&navigation), static_cast<CComponent*>(&life),
                                       static_cast<CComponent*>(&animation)})
            each->entity = &entity;
        samus.entity = her;
        moves.has(&body);
        body.m_bounds_are_old = false;
        navigation.pre_begin_play();
        static const AnimationTreeFile no_file{StringId("made up")};
        animation.m_tree = new AnimationTree(no_file);
        static AnimationTreeFile::Part whole_body;
        whole_body.name = set->name;
        node.m_part = &whole_body, node.m_tree = animation.m_tree, node.m_runs = true, node.m_playing.m30 = &node;
        animation.m_tree->m_entity = &entity, animation.m_tree->m_animated.push_back(&node), animation.m_tree->m144 = &node;
        auto named = std::make_unique<AnimationTree::Named>();
        named->nodes.push_back(&node), named->name = set->name;
        animation.m_tree->m_named.push_back(std::move(named));
        animation.m_actions = &group;
        group.sets.add(set->name, set);
        entity.on = her->on = moves.is_enabled = true, entity.waits_for_group = false;
        entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kAttack)] = entity.ways[size_t(Way::kAIAttack)] = &attacks, entity.ways[size_t(Way::kAINavigation)] = &navigation;
        for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &moves;
        entity.ways[size_t(Way::kLife)] = &life, entity.ways[size_t(Way::kAnimation)] = &animation;
        her->ways[size_t(Way::kSamusMovement)] = &samus;
        for (CBehavior* const each : std::initializer_list<CBehavior*>{&grappled, &on_surface, &number, &since, &stores, &waits, &up, &down, &turns}) each->m_entity = &entity, each->m_tree = &tree;
        tree.m_tasks.push_front({BehaviorStatus::kRunning, &goes_on});
    }
};

Creature* now = nullptr;

// Everything that the nodes and the hold leave behind them.
void show() {
    const Creature& c = *now;
    const Action* const plays = c.node.m_playing.m28;
    std::printf("at %d of %s\n", int(c.node.m_playing.m10 * 30 + 0.5f), plays ? plays->name.c_str() : "");
    say("pushed", c.moves.push), say("leaving", c.moves.push_leaves);
    std::printf("for %x\n", bits(c.moves.push_seconds));
    say("way", c.moves.asked_way), say("look", c.moves.asked_look), say("speed", c.moves.speed);
    std::printf("much %x\n", bits(c.moves.asked_how_much));
    const NavigationMode& mode = *c.navigation.mode();
    if (const auto* const stands = dynamic_cast<const StandingMode*>(&mode)) {
        if (const auto look = mode.m_order.look) say("looks", *look);
        else std::puts("looks -");
        std::printf("goes %x\n", bits(stands->m_to_stand.how_much.value_or(-7.0f)));
        say("to", stands->m_to_stand.place.value_or(Vector3{}));
    }
    const auto hears = [&](const ActionEndListener& who) { return int(std::ranges::count(c.animation.m_ends_told, &who)); };
    std::printf("heard by %d%d%d%d\n", hears(c.up), hears(c.down), hears(c.turns), hears(c.ai));
    std::printf("held %d %x %d %x %d %x '%s'\n", int(c.ai.m_grapple), bits(c.ai.m_grapple_seconds), c.ai.m_is_dragged, bits(c.ai.m_dragged_for), c.ai.m_fires_up, bits(c.ai.m_fires_up_for),
                c.ai.m_action_before.c_str());
    std::printf("up %d %d %d %d '%s'\n", int(c.up.m_does), int(c.up.m_how), c.up.m_were_allowed, c.ai.m1A0, c.up.m_name.c_str());
    say("foot", c.up.m_foot), say("end", c.up.m_end), say("climbs to", c.up.m_look);
    std::printf("down %d %d '%s'\nturns %d %d '%s'\n", int(c.down.m_does), int(c.down.m_how), c.down.m_name.c_str(), int(c.turns.m_does), int(c.turns.m_how), c.turns.m_name.c_str());
    say("waits", c.waits.m_goal), say("then", c.waits.m_looks);
    std::printf("there %d\n", c.waits.m_is_there);
}

// As the animation part does it: who wants to hear no more doesn't.
void tells(ActionEndListener& who, const Action& ended) {
    const bool stays = who.action_ended(ended);
    std::printf("stays %d\n", stays);
    if (!stays) now->animation.stop_listening(who);
}

template <class N>
void does(N& node, const std::string& what, float delta, const Action& ended) {
    if (what == "begin") node.begin();
    if (what == "run") std::printf("it is %d\n", int(node.run(delta)));
    if (what == "abort") std::printf("it is %d\n", int(node.abort()));
    if (what == "ends") node.ends(BehaviorStatus::kSuccess);
    if constexpr (requires { node.action_ended(ended); })
        if (what == "ended") tells(node, ended);
}

}  // namespace

// In place of the game's, which take what they need from files.
bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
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
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            now = new Creature;                      // they all stay to the end: handles may still name them
            now->ai.renew();
        } else if (what == "action") {
            auto* const its = new Action(1);
            its->name = StringId(words.text().c_str());
            const uint32_t frames = words.next();
            its->set = now->set, its->seconds = float(frames) / 30, its->frames = int32_t(frames), its->m04 = Action::kStays, its->m14 = -1, its->flags |= Action::kMovesIt;
            its->events.resize(frames + 1);
            its->animations.add(StringId("Default"), {moving_by(frames, words.three()), StringId("")});
            const uint32_t runs = words.next(), keeps = words.next();
            const int32_t frame = int32_t(words.next());
            if (runs) {
                ActionCall& call = its->calls.emplace_back();
                call.name = StringId("To Run"), call.whole = true;
                call.spans.resize(1);
                call.spans[0].arguments = std::make_unique<NamedValues>();
                NamedValues& of = *call.spans[0].arguments;
                of.set(name_hash("Action"), "relax"), of.set(name_hash("Maintain Frame"), keeps != 0), of.set(name_hash("Frame"), frame);
            }
            now->set->actions.add(its->name, its);
            const Matrix moved = now->animation.motion(0, its->seconds, its, true, true, kMotionPlace);
            std::printf("%x %x %x %x\n", bits(its->seconds), bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
        } else if (what == "around") {
            Matrix at = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : at.rows[row]) each = words.real();
            now->entity.place.take_matrix(at);
            Bounds2& arena = now->ai.m_arena;
            arena.least.x = words.real(), arena.least.y = words.real(), arena.most.x = words.real(), arena.most.y = words.real();
            now->moves.look = words.three();
            now->body.m_bounds.least.x = words.real(), now->body.m_bounds.most.x = words.real();
            const uint32_t is_there = words.next();
            now->her->place = {}, now->her->place.put_at(words.three());
            game_entities().m_player = EntityHandle(is_there ? now->her : nullptr);
        } else if (what == "plays") {
            const Action* const action = now->set->find(StringId(words.text().c_str()), 0);
            now->node.m_playing.m28 = action;
            const uint32_t frame = words.next();
            now->node.m_playing.m10 = action && frame ? action->seconds : 0;
        } else if (what == "is") {
            now->moves.surface_before = CZetaMovement::Surface(words.next()), now->moves.surface = CZetaMovement::Surface(words.next());
            now->life.is(CLifeComponent::State(words.next()));
            now->ai.m1A0 = words.next();
            now->waits.m_is_there = words.next();
        } else if (what == "asks") {
            std::printf("grappled %d\n", now->grappled.holds());
            now->on_surface.m_before = CZetaMovement::Surface(words.next()), now->on_surface.m_now = CZetaMovement::Surface(words.next());
            now->on_surface.m_on_wall = CZetaIsOnSurfaceTypeCondition::OnWall(words.next());
            std::printf("on %d\n", now->on_surface.holds());
            const auto compare = CFloatCondition::Compare(words.next());
            now->ai.m_attacks_here = int32_t(words.next()), now->number.m_number = int32_t(words.next()), now->number.m_compare = compare;
            const uint32_t named = words.next();
            now->number.m_number_name = StringId(named ? "iWallMinAttacks" : "");
            if (named) now->ai.m_values.set(CAIComponent::section(), StringId("iWallMinAttacks"), int32_t(named - 1));
            std::printf("so many %d\n", now->number.holds());
            now->ai.m_since_attack_here = words.real(), now->since.m_seconds = words.real(), now->since.m_compare = compare;
            std::printf("so long %d\nsince %x %d %d\n", now->since.holds(), bits(now->ai.m_since_attack_here), int(now->ai.m_surface), now->ai.m_attacks_here);
        } else if (what == "stores") {
            const uint32_t seed = words.next();
            crt::seed_random(seed);
            std::printf("drawn %x\n", uint32_t(crt::random()));
            crt::seed_random(seed);
            now->stores.m_value = StringId("a place");
            std::printf("it is %d\n", int(now->stores.run(0)));
            Vector3 place{};
            now->ai.m_values.get(CAIComponent::section(), StringId("a place"), &place);
            say("a place", place);
        } else if (what == "node") {
            const std::string which = words.text(), how = words.text(), ended = words.text();
            const float delta = words.real();
            Action action(1);
            action.name = StringId(ended.c_str());
            if (which == "waits") does(now->waits, how, delta, action);
            if (which == "up") {
                now->up.m_attacks_allowed = words.next();
                does(now->up, how, delta, action);
            }
            if (which == "down") does(now->down, how, delta, action);
            if (which == "turns") does(now->turns, how, delta, action);
            show();
        } else if (what == "hold") {
            const std::string how = words.text(), ended = words.text();
            const uint32_t one = words.next(), other = words.next();
            CZetaAIComponent& ai = now->ai;
            if (how == "begins") ai.pull_begins(*now->her);
            if (how == "pulled") ai.pulled(*now->her, int32_t(one), int32_t(other));
            if (how == "ends") ai.pull_ends(*now->her, one != 0);
            if (how == "hears") ai.happened(int16_t(one), nullptr);
            if (how == "step") ai.step(std::bit_cast<float>(one));
            if (how == "ended") {
                Action action(1);
                action.name = StringId(ended.c_str());
                tells(ai, action);
            }
            show();
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
