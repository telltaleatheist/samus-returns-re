// What a blow against a boss's attack leads to, on the requests of tests/world/countered.py, which has the original's side. stdin: a request to a line, its parts apart by tabs; stdout: the answer, and a
// line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/resource/model_file.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kWalls = 3;
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

ActionCall::Span* says = nullptr;                    // the creature's action, of how a counter ends it
bool open = false, starts = false, hangs = false;
std::string started;

struct Words {
    std::vector<std::string> all;
    size_t at = 1;
    std::string text() { return all.at(at++); }
    uint32_t next() { return uint32_t(std::stoul(text(), nullptr, 16)); }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real();
        return {x, y, real()};
    }
    bool skips() { return all.at(at) == "~" ? ++at, true : false; }
};

// A model with one joint, "DC_Grab", which the creature's action leaves where it is.
struct Model : CModelUpdaterComponent {
    DrawnModel item;
    Matrix place = scale_matrix(1, 1, 1);
    Joint* joint = nullptr;
    Model() {
        auto* const object = new ModelObject;
        auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // else it takes a model's file
        new (&skeleton->m_joints) std::vector<Joint>(1);
        skeleton->m_settled = true;
        object->m_skeleton.reset(skeleton);
        item.m_drawn = object, joint = skeleton->m_joints.data(), joint->m_place = &place;
    }
    DrawnModel* drawn_model() override { return &item; }
};

struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};
struct Mind : CBossAIComponent {
    bool lets = true, lets_that_hit = true;
    bool may_be_held(const Grab&, const CEntity&) const override { return lets; }
    bool may_be_held_by(const Hit&) const override { return lets_that_hit; }
    const CClass* get_class() const override { return &CBossAIComponent::s_class; }
};
struct Moves : CCharacterMovement {
    void round_done(const MoveRound&) override {}
    void has(Collider* one) { m_usual = one; }
};

struct World {
    CEntity own, her;
    CAnimationComponent animation;
    Model model;
    Mind mind;
    CCharClassBossAIComponent boss;
    CCharClassBehaviorTreeAIComponent other;
    CCollisionComponent colliders;
    CAIAttackComponent attacks;
    CAbilityComponent melee;
    CGrabComponent grab, hers;
    Life life;
    CCharClassGrabComponent kinds;
    CCharClass samus;
    Moves moves, she_moves;
    CSamusMovement she;
};

void put(CEntity& who, Words& words) {
    const Vector3 at = words.vector(), angles = words.vector();
    who.place = ObjectPlace();
    who.place.take_angles(angles);
    who.put_at(at);
    who.was_placed = who.was_turned = false;
}

void read_joint(World& world, Words& words) {
    world.model.joint->m_name = StringId("none");
    if (words.skips()) return;
    for (auto& row : world.model.place.rows)
        for (float& each : row) each = words.real();
    world.model.joint->m_name = StringId("DC_Grab");
}

void read_says(Words& words) {
    delete std::exchange(says, nullptr);
    if (words.skips()) return;
    says = new ActionCall::Span;
    says->arguments = std::make_unique<NamedValues>();
    for (uint32_t left = words.next(); left; --left) {
        const uint32_t name = name_hash(words.text().c_str());
        const std::string kind = words.text();
        if (kind == "s") says->arguments->set(name, words.text().c_str());
        else if (kind == "f") says->arguments->set(name, words.real());
        else says->arguments->set(name, int32_t(words.next()));
    }
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string_view(tag) == "Attack Fail Action" ? says : nullptr; }
bool msr::game::action_has(const CEntity& who, const char* tag) {
    const std::string_view its = tag;
    return its == "Can Be Grabbed" ? open : its == "Hang" ? hangs : action_tag(who, tag) != nullptr;
}
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return started = name, !flags && !frame && starts; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CTunableAbilityComponent::s_tunable.synchronized_block_time = 0.34f;
    World& world = *new World;                       // it stays to the end
    ActionGroup& group = *new ActionGroup(StringId("Default"));
    auto* const set = new ActionSet(StringId("FullBody"), 8, &group);
    group.sets.add(set->name, set);
    for (const char* const name : {"open", "closed", "one", "two", "third"}) {
        auto* const action = new Action(1);
        action->set = set, action->name = StringId(name), action->frames = 30, action->seconds = 1;
        auto* const moves = new KeptAnimation;
        moves->m_animation.m_object = std::make_unique<AnimationObject>();
        static const std::vector<uint32_t> kFile{0, 0, 0, bits(30), 0};   // of no joint
        moves->m_animation.m_object->m_animation = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kFile.data()), kFile.size() * 4});
        action->animations.add(StringId("Default"), {moves, StringId("")});
        set->actions.add(action->name, action);
    }
    AnimationTreeFile& file = *new AnimationTreeFile(StringId("one"));
    file.root = StringId("FullBody"), file.animated = 1;
    file.nodes.emplace_back().name = StringId("FullBody"), file.nodes.back().type = StringId("CSimpleSkeletalAnimationNode");
    AnimationTree& tree = *new AnimationTree(file);
    world.animation.m_tree = &tree, world.animation.m_actions = &group, world.animation.entity = &world.own;
    world.model.entity = world.mind.entity = world.colliders.entity = world.attacks.entity = world.grab.entity = world.moves.entity = &world.own;
    world.melee.entity = world.hers.entity = world.life.entity = world.she_moves.entity = world.she.entity = &world.her;
    world.samus.name = StringId("samus"), world.her.actor_class = &world.samus, world.grab.settings = &world.kinds;
    CCharClassComponent of_melee;
    of_melee.name = StringId("ABILITY"), world.melee.settings = &of_melee, world.her.parts.append(&world.melee);
    world.own.seconds_left = world.her.seconds_left = -1;

    world.colliders.m_rows.resize(1), world.colliders.m_rows[0].m_collider = std::make_unique<Collider>();
    Collider body, wall;
    CapsuleShape* const shape = new CapsuleShape;
    shape->m_half_length = 30, shape->m_radius = 20;
    body.m_shape.reset(shape), world.moves.has(&body);
    BoxShape* const box = new BoxShape;
    box->m_least = {-1000, -120}, box->m_most = {1000, -60};
    wall.m_shape.reset(box), wall.m_layers = kGeneric, wall.m8A = true;
    LevelShapes level;
    level.m_space.add_group(StringId("walls"), kWalls), level.m_space.add(wall);
    g_level_shapes = &level;

    for (std::string line; std::getline(std::cin, line);) {
        Words words;
        std::istringstream parts(line);
        for (std::string each; std::getline(parts, each, '\t');) words.all.push_back(each);
        const std::string what = words.all.at(0);
        world.own.ways = {}, world.her.ways = {};
        world.own.ways[size_t(Way::kAnimation)] = &world.animation, world.own.ways[size_t(Way::kModelUpdater)] = &world.model, world.own.ways[size_t(Way::kAI)] = &world.mind;
        if (what == "way") {
            const float x = words.real(), y = words.real();
            const Vector2 way{words.real(), words.real()};
            SoonestTouch first;
            const bool any = level.m_space.test_way(kWalls, *shape, place_and_scale({x, y, 0}, {1, 1, 1}), way, &first);
            std::printf("%d %x\n", any, bits(first.m_touch.m_contact.m_share));
        } else if (what == "counters") {
            const float hers = words.real(), theirs = words.real();
            world.her.place = world.own.place = ObjectPlace();
            world.her.place.take_angles({0, hers, 0}), world.own.place.take_angles({0, theirs, 0});
            world.melee.m_begun = words.next(), world.melee.m_seconds = words.real();
            world.mind.m_own = words.next() ? static_cast<CCharClassAIComponent*>(&world.boss) : &world.other;
            read_says(words);
            const std::string kind = words.text();
            world.colliders.m_rows[0].m_kind = StringId(kind.c_str());
            world.own.ways[size_t(Way::kCollision)] = &world.colliders;
            std::printf("%d\n", world.melee.counters(world.own, kind == "-" ? nullptr : world.colliders.m_rows[0].m_collider.get()));
        } else if (what == "countered") {
            put(world.own, words), put(world.her, words);
            const uint32_t kind = words.next();
            read_says(words);
            starts = words.next(), started = "-";
            read_joint(world, words);
            CAIAttackComponent& its = world.attacks;
            its.mD8 = 0, its.m_countered_by = {};
            its.m_fail_seconds = words.real(), world.melee.m_blow = decltype(world.melee.m_blow)(words.next());
            world.own.ways[size_t(Way::kMovement)] = &world.moves;
            Grab grab;
            grab.m_level_with = kind == 2;
            its.countered(world.her, kind ? &grab : nullptr);
            const Vector3 at = world.own.place.place(), by = world.own.place.angles();
            std::printf("plays %s %x %d moved %d %d at %x %x %x by %x %x %x\n", started.empty() ? "-" : started.c_str(), bits(its.mD8), int(its.m_countered_by), world.own.was_placed, world.own.was_turned, bits(at.x),
                        bits(at.y), bits(at.z), bits(by.x), bits(by.y), bits(by.z));
        } else if (what == "reach") {
            put(world.own, words), put(world.her, words);
            world.she_moves.in_air = words.next(), world.moves.in_air = words.next();
            read_joint(world, words);
            world.grab.m_is_ready = words.next(), open = words.next(), world.mind.lets = words.next(), world.mind.lets_that_hit = words.next();
            world.life.m_state = words.next() ? CLifeComponent::State::kAlive : CLifeComponent::State::kDead;
            hangs = words.next(), world.own.seconds_left = std::bit_cast<float>(words.next());
            world.kinds.m_kinds.clear();
            for (uint32_t left = words.next(); left; --left) {
                Grab& kind = world.kinds.m_kinds.emplace_back();
                kind.m_target_class = StringId(words.text().c_str()), kind.m_action = StringId(words.text().c_str());
                if (const std::string target = words.text(); target != "-") kind.m_target_action = StringId(target.c_str());
                kind.m_not_by_melee = words.next();
                for (Grab::Range* const range : {&kind.m_begins, &kind.m_holds}) range->m_least = words.vector(), range->m_most = words.vector(), range->m_on_ground = words.next(), range->m_its_on_ground = words.next();
            }
            world.own.ways[size_t(Way::kMovement)] = &world.moves, world.own.ways[size_t(Way::kGrab)] = &world.grab;
            world.her.ways[size_t(Way::kMovement)] = &world.she_moves, world.her.ways[size_t(Way::kSamusMovement)] = &world.she;
            world.her.ways[size_t(Way::kGrab)] = &world.hers, world.her.ways[size_t(Way::kLife)] = &world.life;
            const auto number = [&](const Grab* which) { return which ? int(which - world.kinds.m_kinds.data()) : -1; };
            std::printf("%d %d\n", number(world.grab.kind_for(world.her)), number(world.grab.kind_after(world.her, Hit{})));
            const uint32_t by = words.next(), state = words.next(), asked = words.next();
            CEntity shot;
            CWeaponMovement flies;
            shot.ways[size_t(Way::kMovement)] = &flies;
            if (by == 2) flies.m_shooter = EntityHandle(&world.her);
            Hit hit;
            hit.m_by = by == 0 ? nullptr : by == 1 ? &world.her : &shot;
            world.hers.m_state = CGrabComponent::State(state);
            world.hers.m_asked = asked == 0 ? EntityHandle() : EntityHandle(asked == 1 ? &world.own : &world.her);
            world.grab.died_of(hit);
            const CEntity* const asks = world.hers.m_asked.get();
            std::printf("asks %d %d\n", int(world.hers.m_state), !asks ? 0 : asks == &world.own ? 1 : 2);
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
