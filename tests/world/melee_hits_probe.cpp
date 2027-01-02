// What Samus's blows strike, on the requests of tests/world/melee_hits.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/class_table.h"
#include "game/world/ability_component.h"
#include "game/world/actor_actions.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/billboard_parts.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/gullugg_ai.h"
#include "game/world/gun_component.h"
#include "game/world/hornoad_ai.h"
#include "game/world/item_life.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/swarm_controller.h"
#include "lua.h"
#include "lauxlib.h"
#include "game/lua/script_garbage.h"
#include "moving_animation.h"

using namespace msr;
using namespace msr::game;

namespace {

enum Scene { kSays = 1, kInAir = 2, kHasBack = 4, kLocks = 8, kNoSamus = 16, kHasAction = 32, kKeeps = 64, kGun = 128, kNoAim = 256, kLocked = 512, kElectric = 1024, kHasArmor = 2048, kArmorOn = 4096, kArmorWasOn = 8192 };
enum Its { kAI = 1, kThing = 4, kDead = 8, kOpen = 16, kNoMovement = 32, kNoLife = 64, kNoBody = 256, kMarked = 512, kCalledBody = 1024, kNoActions = 2048, kUnblocked = 4096, kFlag = 8192, kFrozen = 16384, kOpenToElectric = 32768, kSwarm = 65536 };
const char* const kActions[] = {"leftcrazyinit", "rightcrazyinit", "crazyinit", "crazy", "leftcrazypush", "rightcrazypush", "crazypush", "leftpushshort", "rightpushshort", "pushshort", "leftpush", "rightpush", "push"};
enum How { kEnemy = 1 << 13, kModel = 1 << 14, kWalls = 1 << 15 };
uint32_t scene = 0;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct One;
std::array<std::unique_ptr<One>, 4>* all;
CEntity* hers_is;
Collider* melee;

struct ThingLife : CItemLifeComponent {
    HitResult hit(Hit& hit) override;
};
struct CreatureLife : CCharacterLifeComponent {
    HitResult hit(Hit& hit) override;
};
struct Says : CCharClassAIComponent {
    uint32_t answer = 0;
    Struck struck(const CEntity&) const override { return std::puts("asks 0"), Struck(answer); }
    Struck struck_for(const CEntity&, const Hit&) const override { return std::puts("asks for the hit"), Struck(answer); }
};
struct Creature : CEnemyMovement {                   // in place of what `ground_steps` has
    void turn_to_player() override { std::printf("turns %d\n", number); }
    Vector3 angles_on_path() const override { return {0.25f, -0.5f, 0.75f}; }
    int number = 0;
};
struct Mind : CAIComponent {
    bool can_be_blocked() const override { return !unblocked; }
    void struck(CEntity& by) override { std::printf("struck by her %d %d\n", number, &by == hers_is); }
    int number = 0;
    bool unblocked = false;
};
int whose_is(const Collider* collider);
struct Leader : CSwarmControllerComponent {
    void struck_by_blow(CEntity& her, Collider* with, const Touch& touch, bool electric) override {
        std::printf("swarm %d %d %d %d %x", number, &her == hers_is, with == melee, whose_is(touch.m_collider.get()), touch.m_edge);
        const Contact& at = touch.m_contact;
        for (const Vector3& each : {at.m_at, at.m_toward, at.m_normal}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
        std::printf(" %x %x %d\n", bits(at.m_share), uint32_t(at.m_says), electric);
    }
    int number = 0;
};
std::unique_ptr<Shape> everywhere() {                // so all touch it
    auto round = std::make_unique<CircleShape>();
    round->m_radius = 1e6f;
    return round;
}
struct Armor : CAbilityEnergyShield {
    using CAbilityEnergyShield::CAbilityEnergyShield;
    void be(bool on) {
        for (const State each : {kActive, kReady}) m_states.add({each, nullptr, nullptr, nullptr});   // which do nothing here
        ask(on ? kActive : kReady);
    }
};
const AbilityKind& armor_kind() {
    static const AbilityKind kKind{StringId("EnergyShield"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD")};
    return kKind;
}
// How long the actions made up here are, and where they carry their creature.
const struct { uint32_t frames; Vector3 way; } kWays[] = {{30, {40, 25, 0}}, {12, {-15, -60, 5}}, {0, {0, 0, 0}}, {90, {0, 0, 0}}};
struct Playing {                                     // it plays the one that is asked for, on all of its joints
    Playing() {
        static const AnimationTreeFile no_file{StringId("made up")};
        static AnimationTreeFile::Part whole_body;
        whole_body.name = StringId("FullBody");
        tree = new AnimationTree(no_file);           // it stays to the end, as the node does
        node.m_part = &whole_body, node.m_tree = tree, node.m_runs = true, node.m_playing.m30 = &node;
        tree->m_animated.push_back(&node);
        auto named = std::make_unique<AnimationTree::Named>();
        named->nodes.push_back(&node), named->name = whole_body.name;
        tree->m_named.push_back(std::move(named));
    }
    void play(size_t which) {
        static ActionGroup group{StringId("Default")};
        static ActionSet* const set = new ActionSet(StringId("FullBody"), 1, &group);
        static std::deque<Action> all_of_them;
        if (all_of_them.empty())
            for (const auto& [frames, way] : kWays) {
                Action& made = all_of_them.emplace_back(1);
                made.set = set, made.seconds = float(frames) / 30, made.flags = Action::kMovesIt;
                if (frames) made.animations.add(StringId("Default"), {moving_by(frames, way), StringId("")});
            }
        node.m_playing.m28 = &all_of_them[which];
    }
    AnimationTree* tree;
    CAnimatedNode& node = *new CAnimatedNode;
};
struct One {
    Playing playing;
    CCharClassComponent pictures_settings, leader_settings;   // whose names are those of a swarm's parts while it is one
    CEntity entity;
    CCollisionComponent body;
    CBillboardCollisionComponent groups_body;
    Collider& collider = *(body.m_rows.emplace_back().m_collider = std::make_unique<Collider>());
    CBillboardComponent* pictures = new CBillboardComponent;   // these two are the entity's
    Leader* leader = new Leader;
    void be_swarm(bool is, uint32_t which) {
        pictures_settings.name = StringId(is ? "BILLBOARD" : "-"), leader_settings.name = StringId(is ? "CONTROLLER" : "-");
        collider.m_part = is ? &groups_body : &body;
        std::vector<ColliderRow>& from = groups_body.m_rows.empty() ? body.m_rows : groups_body.m_rows;
        ColliderRow row = std::move(from[groups_body.m_rows.empty() ? 0 : held]);
        groups_body.m_rows.clear(), body.m_rows.clear();
        if (is) {
            for (int i = 0; i < 3; ++i) groups_body.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
            groups_body.m_rows[held = which] = std::move(row);
        }
        else body.m_rows.push_back(std::move(row));
    }
    ColliderRow& collider_row() { return body.m_rows.empty() ? groups_body.m_rows[held] : body.m_rows[0]; }
    size_t held = 0;                                 // the group whose collider that is
    ThingLife thing;
    CreatureLife creature;
    Mind ai;
    CCharClassMovementComponent speeds;
    CMovementComponent any_moves;
    Creature moves;
    CModelUpdaterComponent model;
    CFrozenComponent ice;
    CAnimationComponent animation;                   // that there is one
    Says says;
    CCharClassHornoadAIComponent hornoad;
    CCharClassGulluggAIComponent gullugg;
    CCharClassAIComponent any;
    uint32_t tags = 0, how = 0;
    One() {
        entity.drift_factor = 0.5f, animation.entity = &entity, animation.m_tree = playing.tree;
        collider.m_part = &body, collider.m_shape = everywhere();
        any_moves.settings = moves.settings = &speeds;
        entity.ways[size_t(Way::kAnimation)] = &animation;
        pictures->settings = &pictures_settings, leader->settings = &leader_settings;
        entity.parts.append(pictures), entity.parts.append(leader);
        pictures->m_groups.resize(3);
        for (size_t i = 0; const Vector3& at : {Vector3{0, 0, 0}, Vector3{60, -80, 0}, Vector3{-90, 10, 5}}) pictures->m_groups[i].m_entity = &entity, pictures->m_groups[i++].m_place = at;
        for (CComponent* const each : std::initializer_list<CComponent*>{&body, &groups_body, pictures, leader, &thing, &creature, &ai, &any_moves, &moves}) each->entity = &entity;
    }
};
uint32_t hers = 0;

int whose_is(const Collider* collider) { return int(std::ranges::find_if(*all, [collider](const auto& each) { return &each->collider == collider; }) - all->begin()); }

HitResult is_hit(const CLifeComponent& life, const Hit& hit) {
    const auto which = [](const Collider* of) { return int(std::ranges::find_if(*all, [of](const auto& each) { return &each->collider == of; }) - all->begin()); };
    const int own = int(std::ranges::find_if(*all, [&life](const auto& each) { return &each->thing == &life || &each->creature == &life; }) - all->begin());
    std::printf("hit %d %x %d %d %x", own, bits(hit.m_damage), hit.m_by == hers_is, which(hit.m_touched), hit.m_edge);
    const Contact& at = hit.m_contact;
    for (const Vector3& each : {at.m_at, at.m_toward, at.m_normal}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
    std::printf(" %x %x %d %x\n", bits(at.m_share), uint32_t(at.m_says), hit.m_by_collider == melee, hit.m_kinds);
    return HitResult::kHurt;
}
HitResult ThingLife::hit(Hit& hit) { return is_hit(*this, hit); }
HitResult CreatureLife::hit(Hit& hit) { return is_hit(*this, hit); }

int script_is_called(lua_State* L) {                 // with her, and one more
    const bool says_more = lua_gettop(L) > 1;
    std::printf("script %s", lua_tostring(L, lua_upvalueindex(1)));
    if (says_more) std::printf(" %d", lua_toboolean(L, 2));
    return std::puts(""), 0;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& entity, const char* tag) {
    const std::string its = tag;
    if (&entity == hers_is) return (its == "Hang" && hers & 1) || (its == "Allow Crazy" && hers & 2) || (its == "Melee Damage" && hers & 4) || (its == "Melee" && hers & 8);
    if (!entity.way(Way::kAnimation)) return false;
    for (const auto& each : *all)
        if (&each->entity == &entity) return (its == "Ignore Melee Hit" && each->tags & 1) || (its == "Allow Crazy" && each->tags & 2) || (its == "Flying" && each->tags & 4) || (its == "Ignore Crazy" && each->tags & 8) ||
                                             (its == "Ignore Push" && each->tags & 16) || (its == "Crazy" && each->tags & 32) || (its == "Attack" && each->tags & 64) || (its == "Cant Be Blocked With Melee" && each->tags & 128) ||
                                             (its == "Attack Fail Action" && each->tags & 256);
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) {
    static ActionCall::Span its;
    static ActionCall::Span blow;                    // of the action of a blow
    if (std::string(tag) == "Melee Damage") {
        if (!blow.arguments) blow.arguments = std::make_unique<NamedValues>(), blow.arguments->set(name_hash("CheckCollider"), true);
        return &blow;
    }
    if (std::string(tag) != "Melee Success Action" || !(scene & kSays)) return nullptr;
    its.arguments = std::make_unique<NamedValues>();
    if (scene & kHasAction) its.arguments->set(name_hash("Action"), "wins");
    if (scene & kKeeps) its.arguments->set(name_hash("Maintain Frame"), true);
    return &its;
}
int place_among(const CEntity& entity) { return &entity == hers_is ? 0 : int(std::ranges::find_if(*all, [&entity](const auto& each) { return &each->entity == &entity; }) - all->begin()) + 1; }
bool msr::game::has_action(const CEntity& entity, const char* name) {
    const std::string its = name;
    if (&entity == hers_is) return its != "winsback" || scene & kHasBack;
    const auto at = std::ranges::find(kActions, its);
    return at != std::end(kActions) && (*all)[size_t(place_among(entity) - 1)]->how >> (at - kActions) & 1;
}
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %d '%s' %x %d\n", place_among(entity), name, flags, frame), has_action(entity, name); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

// Of the game's effects only that one is asked for: in place of the file that has them.
SharedEffects& msr::game::shared_effects() {
    static SharedEffects one;
    return one;
}
void msr::game::end_shared_effects() {}
void msr::game::tint(HeldEffect*, const float (&)[4]) {}
SharedEffects::~SharedEffects() = default;
EffectPool::~EffectPool() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::take(const StringId&, bool, EffectKind) { return nullptr; }
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) {}
void SharedEffects::begin(HeldEffect*) {}
HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale) {
    std::printf("effect '%s'", name.c_str());
    for (const float each : {place.x, place.y, place.z, angles.x, angles.y, angles.z, speed, scale.x, scale.y, scale.z}) std::printf(" %x", bits(each));
    return std::puts(""), nullptr;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity entity;
    hers_is = &entity;
    CSamusMovement moves;
    CGunComponent gun;
    CPowerBeamGun beam;
    CAimComponent aim;
    CEntity another;                                 // whom she is locked on already
    CModelUpdaterComponent model;
    CCollisionComponent colliders;
    ColliderRow& row = colliders.m_rows.emplace_back();
    row.m_name = StringId("Melee"), row.m_collider = std::make_unique<Collider>();
    ColliderRow& other_row = colliders.m_rows.emplace_back();
    other_row.m_name = StringId("ElectricMelee"), other_row.m_collider = std::make_unique<Collider>();
    Collider& plain = *colliders.m_rows[0].m_collider;
    Collider& electric = *other_row.m_collider;
    for (Collider* const each : {&plain, &electric}) each->m_shape = everywhere(), each->m_bounds_are_old = false;
    lua::g_state = luaL_newstate();                  // where her script says what is called
    lua_State* const L = lua::g_state;
    lua_newtable(L);
    for (const char* const name : {"OnMeleeAttack", "OnMeleeAttackPush", "OnMeleeAttackCrazy", "OnMeleeAttackImpact", "OnMeleeAttackBlocked"})
        lua_pushstring(L, name), lua_pushcclosure(L, script_is_called, 1), lua_setfield(L, -2, name);
    lua_setglobal(L, "Hers");
    CScriptComponent script;
    script.m_name = String("Hers"), script.entity = &entity, entity.ways[size_t(Way::kScript)] = &script;
    beam.m_charges = true, gun.m_gun = &beam, beam.m_entity = &entity;
    CCharClassAbilityComponent settings;
    for (CComponent* const each : std::initializer_list<CComponent*>{&moves, &gun, &colliders}) each->entity = &entity;
    entity.ways[size_t(Way::kMovement)] = &moves, entity.ways[size_t(Way::kGun)] = &gun, entity.ways[size_t(Way::kCollision)] = &colliders, entity.ways[size_t(Way::kModelUpdater)] = &model;
    entity.drift_factor = 0.75f;
    std::unique_ptr<CAbilityComponent> part;
    std::unique_ptr<CAbility> kept_armor;            // while she can't have it
    Armor* armor = nullptr;
    std::array<std::unique_ptr<One>, 4> theirs;
    all = &theirs;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return number(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "new") {
            part = std::make_unique<CAbilityComponent>();
            part->entity = &entity, part->settings = &settings;
            auto shield = std::make_unique<Armor>(armor_kind());
            armor = shield.get(), armor->m_part = part.get();
            kept_armor = std::move(shield);
            for (int i = 0; auto& each : theirs) each = std::make_unique<One>(), each->ai.number = each->moves.number = each->leader->number = i++;
        } else {
            const uint32_t by = next(), whatever = next();
            scene = next(), hers = next();
            entity.place.put_at(three());
            entity.place.take_angles({0, real(), 0});
            entity.ways[size_t(Way::kAim)] = scene & kNoAim ? nullptr : &aim;
            aim.entity = &entity, aim.lock_on(scene & kLocked ? &another : nullptr);
            model.m_floor = real();
            plain.m_bounds.least = electric.m_bounds.least = {0, 0}, plain.m_bounds.most.x = real(), plain.m_bounds.most.y = real();
            electric.m_bounds.most.x = plain.m_bounds.most.y, electric.m_bounds.most.y = 150;
            Collider& blow = scene & kElectric ? electric : plain;
            melee = &blow;
            if (kept_armor && scene & kHasArmor) part->m_abilities.push_back(std::move(kept_armor));
            if (!kept_armor && !(scene & kHasArmor)) kept_armor = std::move(part->m_abilities.back()), part->m_abilities.clear();
            armor->be(scene & kArmorOn), armor->m_hit_by = EntityHandle();
            entity.ways[size_t(Way::kSamusMovement)] = scene & kNoSamus ? nullptr : &moves;
            moves.in_air = scene & kInAir, settings.m_locks_on = scene & kLocks, gun.mB0 = scene & kGun ? 1 : 2;
            gun.end_charge(false), gun.m_charge_given = false;
            for (auto& each : theirs) {
                const uint32_t is = next();
                each->tags = next();
                const uint32_t answer = next();
                each->entity.place.put_at(three());
                each->how = next(), each->model.m_floor = real(), each->ai.m2C8 = real(), each->ai.m2C4 = -1;
                each->entity.place.take_angles({0, 0, real()}), each->entity.was_turned = false;
                each->be_swarm(is & kSwarm, next());
                const bool is_enemy = each->how & kEnemy;
                CMovementComponent& movement = is_enemy ? each->moves : each->any_moves;
                movement.speed = {7, 8, 9}, movement.push = {0, 0, 0}, movement.push_leaves = {1, 1, 1}, movement.push_seconds = 0;
                each->entity.ways[size_t(Way::kModelUpdater)] = each->how & kModel ? &each->model : nullptr;
                const uint32_t ahead = next();
                each->entity.ways[size_t(Way::kLife)] = is & kNoLife ? nullptr : is & kThing ? static_cast<CComponent*>(&each->thing) : &each->creature;
                each->entity.ways[size_t(Way::kAI)] = is & kAI ? &each->ai : nullptr;
                each->entity.ways[size_t(Way::kMovement)] = is & kNoMovement ? nullptr : &movement;
                each->entity.ways[size_t(Way::kEnemyMovement)] = is & kNoMovement || !is_enemy ? nullptr : &each->moves;
                for (CLifeComponent* const life : std::initializer_list<CLifeComponent*>{&each->thing, &each->creature}) life->m_state = is & kDead ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
                each->entity.ways[size_t(Way::kFrozen)] = &each->ice, each->ice.m_state = is & kFrozen ? CFrozenComponent::State::kInFrame : CFrozenComponent::State::kNot;
                each->thing.m_life = each->creature.m_life = 37.5f;
                each->thing.m_open_to = is & kOpen ? 0x800 : is & kOpenToElectric ? 0x80000000 : 0x7FF;
                each->moves.pushed_by_electric_blow = false;
                each->says.answer = answer;
                CCharClassAIComponent* const own = answer == 0x100 ? &each->hornoad : answer == 0x101 ? &each->gullugg : answer == 0x102 ? &each->any : static_cast<CCharClassAIComponent*>(&each->says);
                own->m_follows = each->how & kWalls ? CCharClassAIComponent::Follows::kWalls : CCharClassAIComponent::Follows::kNothing;
                own->m_struck_only_ahead = ahead & 1, own->m_struck_only_ahead_hanging = ahead & 2, own->m_melee_height = ahead & 4;
                each->playing.play(ahead >> 3);
                each->ai.m_own = own, each->ai.m2CC = -1;
                each->ai.unblocked = is & kUnblocked, each->speeds.motion_speed = is & kFlag ? 0.1f : 1.0f;
                each->entity.ways[size_t(Way::kAnimation)] = is & kNoActions ? nullptr : &each->animation;
                each->entity.ways[size_t(Way::kCollision)] = is & kNoBody ? nullptr : is & kSwarm ? static_cast<CComponent*>(&each->groups_body) : &each->body;
                each->collider_row().m_name = StringId(is & kCalledBody ? "Body" : "Other");
                each->collider.m8A = is & kMarked, each->collider.m_layers = 0x100 | 0x1080;
            }
            EightTouches touches;
            touches.m_count = next();
            for (uint32_t i = 0; i < touches.m_count; ++i) {
                Touch& touch = touches.m_touches[i];
                touch.m_collider = Handle<Collider>(&theirs[next()]->collider);
                touch.m_edge = next();
                touch.m_contact.m_at = three(), touch.m_contact.m_toward = three(), touch.m_contact.m_normal = three();
                touch.m_contact.m_share = real(), touch.m_contact.m_says = decltype(touch.m_contact.m_says)(next());
                next();
            }
            part->m_struck_at = 5, part->m_blow = scene & kElectric ? CAbilityComponent::kElectricBlow : CAbilityComponent::kPlainBlow;
            if (by == 5) {
                if (touches.m_count) part->strike_all(blow, touches);
            } else if (by == 6) {
                Hit hit;
                hit.m_by = &theirs[whatever]->entity;
                std::printf("strikes %d\n", part->strikes_who_touches(hit));
            } else {
                Hit hit;
                hit.m_by = by < 4 ? &theirs[by]->entity : nullptr, hit.m_whatever = whatever;
                hit.m_edge = touches.m_touches[0].m_edge, hit.m_contact = touches.m_touches[0].m_contact;
                const bool keeps = part->keeps_off(hit) == HitResult::kBlocked;
                std::printf("keeps %d\n", keeps ? 4 : 0);
                if (keeps) part->answer(hit);
            }
            if (gun.m_charge_given) std::puts("a full charge");
            for (int i = 0; i < 4; ++i)
                if (aim.m_locked_on.get() == &theirs[size_t(i)]->entity) std::printf("locks on %d\n", i);
            const auto shocked = std::ranges::find_if(theirs, [&](const auto& each) { return &each->entity == armor->m_hit_by.get(); });
            std::printf("the armor %s\n", shocked == theirs.end() ? "-" : std::to_string(shocked - theirs.begin()).c_str());
            std::printf("struck");
            for (const CEntity* const who : part->m_struck) std::printf(" %d", int(std::ranges::find_if(theirs, [who](const auto& each) { return &each->entity == who; }) - theirs.begin()));
            std::printf("%s at %x blocked", part->m_struck.empty() ? " " : "", bits(part->m_struck_at));
            for (const auto& each : theirs) std::printf(" %d", each->ai.m2CC == 0);
            std::puts("");
            for (int i = 0; auto& each : theirs) {
                const CMovementComponent& movement = each->how & kEnemy ? each->moves : each->any_moves;
                std::printf("%d: %x %x", i++, bits(each->ai.m2C4), bits(each->ai.m2C8));
                const auto say = [](const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); };
                say(each->entity.place.angles()), std::printf(" %d", each->entity.was_turned), say(movement.speed), say(movement.push), say(movement.push_leaves);
                std::printf(" %x %d\n", bits(movement.push_seconds), each->how & kEnemy && each->moves.pushed_by_electric_blow);
            }
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
