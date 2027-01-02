// The mines that an Alpha leaves, on the requests of tests/world/alpha_mines.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/ai_states.h"
#include "game/combat/damage_source.h"
#include "game/world/enemy_life.h"
#include "game/world/life_component.h"
#include "game/world/grab_component.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/model_joint.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

extern "C" {
#include "lauxlib.h"
}
#include "sounds_noted.h"
#include "seen_near.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its; }
};

struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

// Every actor file: a mine, with its movement alone.
struct Actor : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        const bool giant = path.find("giant") != std::string::npos;
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text(giant ? "alphagiantelectricmine" : "alphaelectricmine"), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("MOVEMENT"), text(giant ? "CAlphaGiantElectricMineMovement" : "CAlphaElectricMineMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                             // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

constexpr char kLeaves[] = "attackgiantelectricmine";
bool plays_leaving;
std::set<std::string> its_tags, her_tags, may_start;
const CEntity* she = nullptr;

// In place of the two rams: whether they may come is said.
struct Ram : CAttack {
    bool may = false;
    bool may_be_chosen(const AttackAsked&, int32_t) const override { return may; }
};

struct Moves : CEnemyMovement {
    Collider body;                                   // whose size a way to a path asks for
    Moves() {
        body.m_bounds.least = {-60, -60}, body.m_bounds.most = {60, 60}, body.m_bounds_are_old = false;
        m_usual = &body;
    }
};

struct Alpha : CAlphaAIComponent {
    using CAlphaAIComponent::step_after_hits;
    using CAIComponent::is_level_path;
};

struct Creature {
    CCharClassAlphaAIComponent settings;
    Alpha ai;
    CCharClassGammaAIComponent gamma_settings;
    CGammaAIComponent gamma;
    CEnemyLifeComponent life;
    CGrabComponent holds;
    CAINavigationComponent navigation;
    CCharClassAINavigationComponent navigation_settings;
    CAIAttackComponent part;
    CCharClassEnemyMovement moving_settings;
    Moves moves;
    CSamusMovement samus;
    CCharClassAttack none;                           // so that what all attacks ask for is asked in vain
    Ram ram, triple;
    std::vector<CEntity*> mines;
    CAttack& attack(const std::string& name) { return name == "ram" ? static_cast<CAttack&>(ram) : name == "mines" ? static_cast<CAttack&>(ai.m_mines_attack) : name == "giant" ? static_cast<CAttack&>(ai.m_giant_mine_attack) : ai.m_single_mines; }
};

std::unique_ptr<Shape> circle(float at) {
    auto its = std::make_unique<CircleShape>();
    its->m_middle = {at, 0}, its->m_radius = 10;
    return its;
}

template <class T> void say(const char* name, const std::optional<T>& what) {
    std::printf(" %s", name);
    if (!what) return void(std::printf(" -"));
    if constexpr (std::is_same_v<T, Vector3>) say(*what);
    else if constexpr (std::is_same_v<T, float>) std::printf(" %x", bits(*what));
    else if constexpr (std::is_enum_v<T>) std::printf(" %x", unsigned(*what));
    else if constexpr (std::is_pointer_v<T>) std::printf(" %s", *what ? (*what)->name.c_str() : "none");
    else std::printf(" 1");
}

void show(Creature& of) {
    const CAlphaAIComponent& a = of.ai;
    std::printf("mines %d %x %x %x %d %d %d at", a.m_leaves_mines, bits(a.m_mine_distance), bits(a.m_since_mine), bits(a.m_mine_in), a.m_mine, a.m_mine_first, a.m_mine_first_before);
    say(a.m_mine_at), std::printf(" left %u\n", a.m_mines_left);
    for (uint32_t i = 0; i < a.m_mines_left; ++i)
        if (CEntity* const mine = a.m_mines[i].get(); mine && std::find(of.mines.begin(), of.mines.end(), mine) == of.mines.end()) of.mines.push_back(mine);
    for (CEntity* const mine : of.mines) {
        const auto& moves = dynamic_cast<const CWeaponMovement&>(*mine->part(StringId("MOVEMENT")));
        std::printf("mine"), say(mine->place.place()), std::printf(" way"), say(moves.way), std::printf(" %x %d\n", bits(moves.how_much), moves.m_shooter.get() == a.entity);
    }
    const CAlphaSingleElectricMinesAttack& s = a.m_single_mines;
    std::printf("attack %x %d single %x %x %d at once %d\n", bits(a.m_mines_attack.m_for), a.m_mines_attack.m_may_ram, bits(s.m_for), bits(s.m_waits), s.m_was_ahead, a.m_attacks_now);
    const NavigationMode& mode = *of.navigation.mode();
    std::printf("goes %d", int(mode.m_kind));
    say("look", mode.m_order.look), say("much", mode.m_order.how_much);
    if (const auto* const stands = dynamic_cast<const StandingMode*>(&mode)) say("stands", stands->m_to_stand.how_much), say("place", stands->m_to_stand.place);
    if (const auto* const follows = dynamic_cast<const FollowingMode*>(&mode)) {
        const PathOrder& its = follows->m_follow;
        say("follows", follows->wanted()), say("path", its.path), say("type", its.type), say("reached", its.reached_at), say("ahead", its.looks_ahead), say("change", its.change_a_second);
        say("up", its.looks_up), say("full", its.full_look_up_at), say("most", its.most_look_up);
    }
    std::puts("");
}

void show_giant(const Creature& of) {
    const CAlphaGiantElectricMineAttack& its = of.ai.m_giant_mine_attack;
    std::printf("giant %x %d %d taken %d\n", bits(its.m_for), its.m_was_ahead, its.m_left_it, shared_effects().m_electric_ground.m_taken);
}

// What a missile's effect is told.
struct Told : EffectObject {
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    void set_on(bool on) override { m_on = on; }
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return &system; }
    void restart() override { ++restarts; }
    void end_after_last() override { ends = true; }
    ParticleSystem system;
    int restarts = 0;
    bool ends = false;
};
struct Shot {
    Shot() {
        entity.ways[size_t(Way::kFX)] = &effects, effects.entity = &entity, entity.on = true;
        effects.m_kept.push_back({.m_effect = &held, .m_name = StringId("dissabled")});
    }
    ~Shot() { effects.m_kept.clear(); }
    CEntity entity;
    CFXComponent effects, its_effects;
    CMissileMovement missile;
    CProjectileMovement other;
    HeldEffect held{std::make_unique<Told>(), HeldEffect::kOfParticles};
};
bool makes_sparks, has_joint, shot_is;
const char* kind = "core";
Shot* shot;                                          // stays to the end
Matrix body_at;
const ActionCall::Span* its_control;

// What metroid_reacts.py asks for: the two that ice and Super Missiles do something to.
bool reacts(Creature& of, const std::string& what, Words& words) {
    static const char* const kTags[] = {"Flying", "Alpha Allow Missile Stagger", "Alpha Ignore Super Missile Reaction", "Gamma Ignore Super Missile Reaction"};
    static const char* const kActions[] = {"dodge", "stagger", "staggercorner", "frozenimpact", "unfreeze", "airstagger", "airstaggercorner", "airdodge"};
    CAlphaAIComponent& a = of.ai;
    CGammaAIComponent& g = of.gamma;
    CEntity& entity = *a.entity;
    const auto hit = [&words] {
        Hit its;
        its.m_kinds = words.next(), its.m_damage = words.real();
        its.m_contact.m_toward.x = words.real(), its.m_contact.m_toward.y = words.real(), its.m_contact.m_says = Contact::kToward;
        return its;
    };
    of.moves.speed = {NAN, 0, 0};
    if (what == "goes") {
        std::vector<std::string> names;
        for (std::string name; !(name = words.text()).empty();) names.push_back(name);
        g.take_settings(&of.gamma_settings, false), g.entity = &entity;
        of.settings.m_hit_speed_curve = of.gamma_settings.m_hit_speed_curve = StringId("2ais");
        for (CAIComponent* const each : {static_cast<CAIComponent*>(&a), static_cast<CAIComponent*>(&g)}) {
            each->m_preset_paths.clear();
            each->m_preset_paths.append(List<String>());
            for (const std::string& name : names)
                if (Alpha::is_level_path(name.c_str())) each->m_preset_paths[0].append(String(name.c_str()));
        }
    } else if (what == "numbers_of") {
        CCharClassAlphaAIComponent& its = of.settings;
        of.moving_settings.motion_speed = words.real();
        for (float* const each : {&its.m_stagger, &its.m_frozen_for, &its.m_frozen_speed, &its.m_frozen_charged_for, &its.m_frozen_charged_speed, &its.m_frozen_charged_damage, &its.m_hit_speed_chance, &its.m_hit_speed, &its.m_hit_speed_for}) *each = words.real();
        of.gamma_settings.m_stagger = its.m_stagger, of.gamma_settings.m_hit_speed_chance = its.m_hit_speed_chance, of.gamma_settings.m_hit_speed = its.m_hit_speed, of.gamma_settings.m_hit_speed_for = its.m_hit_speed_for;
    } else if (what == "so") {
        a.m_frozen = CAlphaAIComponent::Frozen(words.next());
        for (float* const each : {&a.m_frozen_left, &a.m_frozen_damage, &a.m_speed.m_now, &a.m_speed.m_wanted, &a.m_speed.m_left, &a.m_speed.m_for, &a.m_thrown_for, &a.m8C4, &a.m_speed_factor}) *each = words.real();
        g.m_speed = a.m_speed, g.m_thrown_for = a.m_thrown_for;
    } else if (what == "may_do") {
        const uint32_t tags = words.next(), may = words.next(), held = words.next();
        its_tags.clear(), may_start.clear();
        for (uint32_t i = 0; i < std::size(kTags); ++i)
            if (tags >> i & 1) its_tags.insert(kTags[i]);
        for (uint32_t i = 0; i < std::size(kActions); ++i)
            if (may >> i & 1) may_start.insert(kActions[i]);
        entity.ways[size_t(Way::kGrab)] = held ? &of.holds : nullptr;
        of.holds.m_holder = EntityHandle(held == 2 ? &entity : nullptr);
        entity.ways[size_t(Way::kLife)] = &of.life;
        of.life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State(1);
    } else if (what == "keeps_off") {
        static const char* const kParts[] = {"core", "head", "mouth", "neck", "chin", "back", "arm"};
        static ActionCall::Span spans[6];
        static const char* const kSays[][2] = {{nullptr, "lightningbody"}, {"trail", "lightningbody"}, {"", "lightningbody"}, {nullptr, "trail"}, {"lightningbody", nullptr}, {nullptr, nullptr}};
        if (!spans[0].arguments)
            for (size_t i = 0; i < std::size(spans); ++i) {
                spans[i].arguments = std::make_unique<NamedValues>();
                for (int side = 0; side < 2; ++side)
                    if (kSays[i][side]) spans[i].arguments->set(StringId(side ? "Active" : "Enabled"), kSays[i][side]);
            }
        const uint32_t which = words.next();
        its_control = which ? &spans[which - 1] : nullptr;
        g.m_core_is_protected = words.next();
        const uint32_t how = words.next();
        if (how & 1) its_tags.insert("Gamma FX Mouth");
        g.m_shell_tag = how & 2 ? &spans[0] : nullptr;
        of.settings.m_plasma_effect = of.gamma_settings.m_plasma_effect = StringId(how & 4 ? "sparks" : "");
        of.settings.m_missile_plasma_effect = of.gamma_settings.m_missile_plasma_effect = StringId(how & 8 ? "dissabled" : "");
        makes_sparks = how & 16, has_joint = how & 128;
        shot->entity.ways[size_t(Way::kMovement)] = how & 32 ? static_cast<CComponent*>(&shot->missile) : &shot->other;
        shot_is = how & 96, entity.ways[size_t(Way::kFX)] = &shot->its_effects;
        kind = kParts[words.next()];
        g.m_no_sparks_for = words.real();
        for (auto& row : body_at.rows)
            for (float& each : row) each = words.real();
    } else if (what == "hurts") {
        a.was_hurt(hit());
    } else if (what == "passes") {
        const float delta = words.real();
        if (!is_dead(&entity)) of.ai.step_after_hits(delta);
    } else if (what == "alpha" || what == "gamma") {
        CBaseAlphaAIComponent& its = what == "alpha" ? static_cast<CBaseAlphaAIComponent&>(a) : g;
        entity.ways[size_t(Way::kAI)] = &its;
        its.m_fights = true;
        auto& colliders = *dynamic_cast<CCollisionComponent*>(entity.way(Way::kCollision));
        colliders.m_rows[0].m_kind = StringId(kind);
        Hit its_hit = hit();
        its_hit.m_contact.m_at = {120, -40, 7}, its_hit.m_contact.m_toward.z = 0.25f, its_hit.m_by = shot_is ? &shot->entity : nullptr;
        auto& told = static_cast<Told&>(shot->held.m_object);
        shot->effects.m_kept.begin()->m_was_on = told.system.m_emits = told.ends = false, told.restarts = 0;
        its_hit.m_touched = colliders.m_rows[0].m_collider.get();
        const HitResult answer = its.met_hit(its_hit);
        if (const Vector3& at = of.moves.speed; !std::isnan(at.x)) std::printf("thrown %x %x %x\n", bits(at.x), bits(at.y), bits(at.z)), of.moves.speed.x = NAN;
        if (told.restarts) std::printf("activate dissabled %d %d\nenable dissabled %d %d\n", told.system.m_emits, told.ends, shot->effects.m_kept.begin()->m_was_on, told.restarts);
        std::printf("answers %d\n", int(answer));
        kind = "core", its_control = nullptr, makes_sparks = shot_is = false, entity.ways[size_t(Way::kFX)] = nullptr;
        of.settings.m_plasma_effect = of.settings.m_missile_plasma_effect = of.gamma_settings.m_plasma_effect = of.gamma_settings.m_missile_plasma_effect = StringId("");
        entity.ways[size_t(Way::kAI)] = &a;
    } else {
        return false;
    }
    if (const Vector3& at = of.moves.speed; !std::isnan(at.x)) std::printf("thrown %x %x %x\n", bits(at.x), bits(at.y), bits(at.z));
    std::printf("ice %d", int(a.m_frozen));
    for (const float each : {a.m_frozen_left, a.m_frozen_damage}) std::printf(" %x", bits(each));
    std::printf(" speed");
    for (const float each : {a.m_speed.m_now, a.m_speed.m_wanted, a.m_speed.m_left, a.m_speed.m_for}) std::printf(" %x", bits(each));
    std::printf(" so %x thrown %x %x gamma", bits(a.speed_factor()), bits(a.m_thrown_for), bits(a.m8C4));
    for (const float each : {g.m_speed.m_now, g.m_speed.m_wanted, g.m_speed.m_left, g.m_speed.m_for, g.m_thrown_for, g.m_no_sparks_for}) std::printf(" %x", bits(each));
    std::puts("");
    return true;
}

FollowingMode* following(Creature& of) { return const_cast<FollowingMode*>(dynamic_cast<const FollowingMode*>(of.navigation.mode())); }

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& of, const char* tag) { return (&of == she ? her_tags : its_tags).contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string(tag) == "FX Control" ? its_control : nullptr; }
bool msr::game::matrix_of_joint(const CEntity&, const StringId&, Matrix* out) {
    if (has_joint) *out = body_at;
    return has_joint;
}
void CFXComponent::show_with_joint(const StringId&, const StringId&, const char*, const Vector3&, const Vector3&) {}
void CFXComponent::end_and_let_go(const StringId&) {}
bool CFXComponent::fire_with_joint(const StringId& path, const char*, const Vector3& at, const Vector3& angles) {
    if (makes_sparks) std::printf("sparks %s", path.c_str()), say(at), say(angles), std::printf("\n");
    return makes_sparks;
}
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) {
    std::printf("starts '%s' bf800000 %x %d\n", name, flags, frame);
    return may_start.contains(name);
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return plays_leaving && (std::string(name) == "attacksingleelectricmines" || std::string(name) == kLeaves); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    shot = new Shot;
    SoundsNoted sounds;
    crt::set_game_float_mode();
    CInterpolationComponent seen;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);   // these stay to the end
    classes.load(StringId("alphaelectricmine"), "memory:alphaelectricmine");
    classes.load(StringId("alphagiantelectricmine"), "memory:alphagiantelectricmine");
    CEntity &entity = *new CEntity, &hers = *new CEntity;
    she = &hers;
    CAnimationComponent &animation = *new CAnimationComponent, &her_animation = *new CAnimationComponent;
    animation.entity = &entity, her_animation.entity = &hers;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action& playing = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &playing;
    tree.m_animated.push_back(&node);
    animation.m_tree = &tree;
    CCollisionComponent& colliders = *new CCollisionComponent;
    colliders.entity = &entity;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    colliders.m_rows[0].m_collider->m_shape = circle(5.0f);
    Collider hers_all;                               // hers, at the same place as what can be electric, or it is far from there
    std::unique_ptr<Creature> now;
    Scenario* scenario = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        bool shows = false;
        if (what == "hear") entity.ways[size_t(Way::kAudio)] = &sounds;   // from now on the lines have its sounds
        else if (what == "new") {
            entity.ways = hers.ways = {};
            now = std::make_unique<Creature>();
            now->navigation.take_settings(&now->navigation_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->part), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->samus.entity = &hers;
            now->moves.its = &now->moving_settings, now->moves.settings = &now->moving_settings;
            now->moving_settings.flying_relax = StringId("relaxes");
            now->navigation_settings.m_looks_ahead = 10;
            now->navigation.pre_begin_play();
            entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves, entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAIAttack)] = &now->part;
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation, entity.ways[size_t(Way::kAnimation)] = &animation;
            hers.ways[size_t(Way::kAnimation)] = &her_animation, hers.ways[size_t(Way::kPlayerMovement)] = &now->samus;
            entity.ways[size_t(Way::kCollision)] = &colliders;
            now->life.entity = now->holds.entity = &entity;
            scenario = new Scenario(game_entities(), StringId("a"), StringId("b"));
            game_entities().m_scenario = scenario;
        } else if (what == "settings") {
            now->settings.m_type = CCharClassAlphaAIComponent::Type(words.next());
            now->settings.add_presets();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            now->ai.entity = &entity;
            now->ram.take_settings(&now->settings.m_ram), now->triple.take_settings(&now->settings.m_triple_ram);
            now->ai.m_attacks.begin()[0] = &now->ram, now->ai.m_attacks.begin()[1] = &now->triple;
            for (CAttack* const each : now->ai.m_attacks) each->m_entity = &entity;
            const auto& mines = now->settings.m_mines_attack;
            const auto& single = now->settings.m_single_mines;
            const auto tell = [](const CCharClassAttack& its, std::initializer_list<float> numbers) {
                std::printf("'%s' '%s' %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying));
                for (const float each : {its.m_on_screen_for, its.m_after_fight_began}) std::printf(" %x", bits(each));
                for (const float each : numbers) std::printf(" %x", bits(each));
                std::puts("");
                for (uint32_t i = 0; i < its.m_presets.size(); ++i) {
                    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(int32_t(i)));
                    std::printf("preset");
                    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far}) std::printf(" %x", bits(each));
                    std::printf(" %d\n", preset.m_looks_to_target);
                }
            };
            tell(mines, {mines.m_lasts, mines.m_pause_chance, mines.m_again_after, mines.m_again_if_pushed, mines.m_how_much, mines.m_ram_chance});
            tell(single, {single.m_lasts, single.m_near});
            const auto& giant = now->settings.m_giant_mine;
            tell(giant, {giant.m_mine_offset.x, giant.m_mine_offset.y, giant.m_mine_offset.z, giant.m_lasts});
        } else if (what == "paths") {
            crt::seed_random(words.next());
            for (uint32_t left = words.next(); left--;) {
                const std::string name = words.text();
                LevelPath path{StringId(name.c_str()), std::vector<std::vector<Vector3>>(words.next())};
                for (auto& each : path.lines) {
                    each.resize(words.next());
                    for (Vector3& at : each) at = words.vector();
                }
                scenario->m_paths.push_back(std::move(path));
            }
        } else if (what == "takes") {
            for (std::string name; !(name = words.text()).empty();) now->ai.add_mine_path(0, name.c_str());
            std::printf("takes %u\n", now->ai.mine_paths().size());
        } else if (what == "takes_in") {
            while (words.line >> std::ws && !words.line.eof()) {
                const float layer = words.real();
                now->ai.add_layer_mine_path(layer, words.text().c_str());
            }
        } else if (what == "layers") {
            ArenaLayers& its = now->ai.m_layers;
            its.m_shapes.clear();
            for (uint32_t left = words.next(); left--;) its.m_shapes.append(nullptr);
            now->ai.m_mines_if_hanging = words.next(), its.m_here_for = words.real();
            for (int32_t* const each : {&its.m_next, &its.m_now, &its.m_own, &its.m_hers}) *each = int32_t(words.next());
        } else if (what == "ground") {
            now->ai.m_own_floor = int32_t(words.next()), now->ai.m_her_floor = int32_t(words.next());
            const uint32_t has = words.next();
            colliders.m_rows[0].m_name = StringId(has ? "electrify" : "other");
            now->samus.m_hittable = has < 2 ? &hers_all : nullptr;
            hers_all.m_shape = circle(words.next() ? 5.0f : 500.0f);
            shared_effects().m_electric_ground.m_taken = words.next();
            now->ai.m_path.clear();
            now->ai.m_path.m_closed = words.next();
            while (words.line >> std::ws && !words.line.eof()) {
                const float x = words.real(), y = words.real();
                now->ai.m_path.m_points.append({{x, y}});
            }
        } else if (what == "falls") {
            words.next(), words.next();              // what the original's mine has before: ours is new
            ElectricArea& its = now->ai.m_electric;
            its = {};
            its.m_surface = words.next(), its.m_outline.m_closed = words.next(), its.m_outline.m_bounds_are_old = words.next(), its.m_outline.m18 = words.real();
            const Vector2 least{words.real(), words.real()}, most{words.real(), words.real()};
            its.m_outline.m_bounds = {least, most};
            while (words.line >> std::ws && !words.line.eof()) {
                const float x = words.real(), y = words.real();
                its.m_outline.m_corners.append({{x, y}, words.next()});
            }
            now->ai.m_giant_mine_attack.event_148();
            CEntity& mine = *game_entities().m_waiting.back();
            const auto& moves = dynamic_cast<const CAlphaGiantElectricMineMovement&>(*mine.part(StringId("MOVEMENT")));
            std::printf("falls from"), say(mine.place.place()), std::printf(" way"), say(moves.way);
            std::printf(" %x %x %d floor %d %x\n", bits(moves.how_much), bits(moves.m_goes_after), moves.m_shooter.get() == &entity, moves.m_has_floor, moves.m_has_floor ? bits(moves.m_floor) : 0);
            const Polygon& area = moves.m_area.m_outline;
            std::printf("area");
            if (area.m_corners.empty()) std::printf(" ");
            for (const Polygon::Corner& each : area.m_corners) std::printf(" %x %x %x", bits(each.at.x), bits(each.at.y), each.m_surface);
            const Bounds2& b = area.m_bounds;
            std::printf(" %x %d %d %x %x %x %x %x\n", bits(area.m18), area.m_closed, area.m_bounds_are_old, bits(b.least.x), bits(b.least.y), bits(b.most.x), bits(b.most.y), moves.m_area.m_surface);
            show_giant(*now);
        } else if (what == "numbers") {
            auto& mines = now->settings.m_mines_attack;
            auto& single = now->settings.m_single_mines;
            for (float* const each : {&mines.m_lasts, &mines.m_pause_chance, &mines.m_again_after, &mines.m_again_if_pushed, &mines.m_how_much, &mines.m_ram_chance, &single.m_lasts, &single.m_near}) *each = words.real();
            now->settings.m_giant_mine.m_mine_offset = words.vector(), now->settings.m_giant_mine.m_lasts = words.real();
            now->settings.m_mine_offset = words.vector();
            now->settings.m_mines_most_pause = words.real(), now->settings.m_mines_most_distance = words.real(), now->settings.m_mines_least_distance = words.real();
            words.next();                            // its effect: none
            now->settings.m_mines_apart = words.real(), now->settings.m_mines_after = words.real(), now->none.m_after_fight_began = words.real();
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->samus.space_jumps = int32_t(words.next());
            const Vector3 here = words.vector(), her = words.vector();
            const float turn = words.real();
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            its_tags.clear(), her_tags.clear(), may_start = {"relaxes"};
            if (how >> 1 & 1) its_tags.insert("Dodge");
            if (how >> 2 & 1) her_tags.insert("Hang");
            if (how >> 3 & 1) her_tags.insert("Spin Jump");
            hers.ways[size_t(Way::kSamusMovement)] = how & 16 ? nullptr : &now->samus;
            now->ai.m_target_inside = how >> 5 & 1;
            plays_leaving = how >> 6 & 1;
            if (how >> 7 & 1) may_start.insert("attacksingleelectricmines"), may_start.insert(kLeaves);
            now->ram.may = how >> 8 & 1, now->triple.may = how >> 9 & 1;
            entity.place = {}, hers.place = {};
            entity.place.put_at(here), hers.place.put_at(her);
            entity.place.take_angles({0, turn, 0});
            put_seen_near(entity, seen);
        } else if (what == "ai") {
            CAlphaAIComponent& ai = now->ai;
            ai.m8CC = words.real(), ai.m2C8 = words.real(), ai.m_since_attack = words.real(), ai.m_fights_for = words.real(), ai.m_mine_in = words.real();
            g_game->m_game_time = words.real();
            now->settings.m_type = CCharClassAlphaAIComponent::Type(words.next());
        } else if (what == "done") {
            const std::string name = words.text();
            g_game->m_game_time = words.real();
            now->ai.remember(now->attack(name));
        } else if (what == "gone") {
            if (!now->mines.empty()) now->mines.back()->m_link.renew();
        } else if (what == "mode") {
            NavigationOrder order;
            order.kind = NavigationOrder::Kind::kFollowPath;
            order.follow.path = find(scenario->m_paths, StringId(words.text().c_str()));
            order.follow.type = PathOrder::Type(words.next());
            now->navigation.order(order, true);
            FollowingMode& mode = *following(*now);
            mode.m_at = int32_t(words.next()), mode.m_way = int32_t(words.next()), mode.m_first = int32_t(words.next());
        } else if (what == "turns") {
            std::printf("turns %d\n", following(*now)->turns_round_within(words.real()));
        } else if (what == "may") {
            CAttack& attack = now->attack(words.text());
            const CCharClassAttack* const its = attack.m_its;
            attack.m_its = &now->none;
            now->ai.m_on_screen_for = 5;
            std::printf("may %d\n", attack.may_be_chosen({.m_own = &entity, .m_done = &now->ai.m_done}, 0));
            attack.m_its = its;
        } else if (reacts(*now, what, words)) {
        } else if (what == "pause") {
            std::printf("pause %x\n", bits(now->ai.m_mines_attack.pause_after(entity, 0)));
        } else {
            shows = true;
            if (what == "starts") now->ai.start_mines(int32_t(words.next()));
            if (what == "stops") now->ai.stop_mines();
            if (what == "leaves") now->ai.step_mines(words.real());
            if (what == "begins") now->attack(words.text()).begins();
            if (what == "ends") now->attack(words.text()).ends();
            if (what == "step") {
                CAttack& attack = now->attack(words.text());
                attack.step(words.real());
            }
        }
        if (shows) show(*now), show_giant(*now);
        if (const FollowingMode* const mode = now ? following(*now) : nullptr; shows && mode) std::printf("mode %x %x %x\n", uint32_t(mode->m_at), uint32_t(mode->m_way), uint32_t(mode->m_first));
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
