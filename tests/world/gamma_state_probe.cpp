// What a Gamma keeps of itself and decides by it, on the requests of tests/world/gamma_state.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <array>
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
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_pieces.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/nav_mesh.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kEffects[] = {"lightningcore", "outcorelightning", "iceparticles", "icemodelcomplete", "icemodel", "coreprotected", "chargelightning"};
constexpr const char *kMaterials[] = {"MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01", "MP_TransCubeMtl00_00"}, *kParts[] = {"C01_ClosedHead_Ch", "C01_Electricity_Ch"};
enum Has { kAnimation, kFX, kModel, kMovement, kLife, kDead, kNavigation, kFollows, kFlies, kStaggers, kMayStagger, kStarts, kFloors, kTarget, kHerMovement, kHerInAir, kSees, kInAir, kPlaysStagger, kArena, kKept, kValve, kCovers, kSounds, kScript, kColliders, kGroup };

uint32_t has = 0;
std::vector<int32_t> drawn;                          // what comes next of random numbers, the last first
bool is(Has what) { return has >> what & 1; }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
    bool more() { return bool(line >> std::ws) && !line.eof(); }
};

// Its own functions that only its step calls.
template <auto kFunction, class Named> struct Opened {
    friend auto function_of(Named) { return kFunction; }
};
struct Seeing { friend auto function_of(Seeing); };
struct Covers { friend auto function_of(Covers); };
struct Thaws { friend auto function_of(Thaws); };
template struct Opened<&CGammaAIComponent::step_sight, Seeing>;
template struct Opened<&CGammaAIComponent::protect_core, Covers>;
template struct Opened<&CGammaAIComponent::thaw, Thaws>;

struct Gamma : CGammaAIComponent {
    bool sees(Sight, const SightLine&) const override { return is(kSees); }
};
struct Moves : CGammaMovement {
    void air_changed() override { std::puts("leaves the ground"); }
};
struct Navigation : CAINavigationComponent {
    using CAINavigationComponent::m_mode;
};
// It says what would begin, and begins nothing.
struct Part : CGammaAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool, int32_t frame) override { return std::printf("begins %s %x %u '' %d\n", action.c_str(), bits(seconds), flags, frame), false; }
};

struct One {
    CCharClassComponent settings;
    CEntity entity;
    One(const char* name, const char* part, std::unique_ptr<CComponent> its) {
        settings.name = StringId(part);
        entity.name = StringId(name);
        its->take_settings(&settings, false);
        entity.add(std::move(its));
    }
};

std::vector<float*> floats_of(Gamma& a) {
    return {&a.m_unreached_for, &a.m_since_hurt, &a.m_since_attack, &a.m_cries_in, &a.m_cry_pause, &a.m_frozen_left, &a.m_thaws_in, &a.m_landing_in, &a.m_takeoff_in, &a.m_takeoff_at_last_in, &a.m_flight_in, &a.m_no_valve_for, &a.m_frozen_damage,
            &a.m_sees_for, &a.m_sees_not_for, &a.m_target_over_for, &a.m_target_not_over_for, &a.m_same_floor_for, &a.m_core_protected_for, &a.m_speed.m_now, &a.m_speed.m_wanted, &a.m_speed.m_left, &a.m_speed.m_for, &a.m_shell_seen_for,
            &a.m_thrown_for, &a.m_since_cry, &a.m_cries_at, &a.m_stagger_damage, &a.m_since_stagger, &a.m_arena_life, &a.m_no_sparks_for};
}
std::vector<bool*> flags_of(Gamma& a) {
    return {&a.m_is_frozen, &a.m_thaws_on_ground, &a.m_begins_to_thaw, &a.m_wants_to_land, &a.m_wants_to_take_off, &a.m_wants_to_flee, &a.m_wants_a_valve, nullptr, &a.m_was_climbing, &a.m_sees_target, &a.m_target_over_floor, &a.m_ignores_time,
            &a.m_is_in_valve, &a.m_core_is_protected, &a.m_protects_core};
}
std::vector<int32_t*> whole_of(Gamma& a) { return {&a.m810, &a.m_ground_attacks, &a.m_air_attacks, reinterpret_cast<int32_t*>(&a.m_climb), &a.m_own_floor, &a.m_her_floor}; }

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) {
    const std::string its = tag;
    return its == "Flying" ? is(kFlies) : its == "Stagger" ? is(kStaggers) : its == "Can Be Staggered" && is(kMayStagger);
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity& who, const char* name, uint32_t flags, int32_t) { return who.way(Way::kAnimation) && (std::printf("plays %s %u\n", name, flags), is(kStarts)); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return std::string(name) == "stagger" && is(kPlaysStagger); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
void msr::game::fly_off_in_pieces(const CEntity&, const StringId& actor, int count, const Vector3& least, const Vector3& most) {
    std::printf("pieces %s %d", actor.c_str(), count);
    for (const float each : {least.x, least.y, least.z, most.x, most.y, most.z}) std::printf(" %x", bits(each));
    std::puts("");
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();
    EntityLists& lists = game_entities();
    One point("Point", "SPAWNPOINT", std::make_unique<CSpawnPointComponent>()), group("Group", "SPAWNGROUP", std::make_unique<CSpawnGroupComponent>());
    static_cast<CSpawnPointComponent&>(*point.entity.parts[0]).m_group = EntityHandle(&group.entity);
    Scenario level(lists, StringId("level"), StringId("scenario"));
    lists.m_scenario = &level;
    level.m_actors.emplace_back(&point.entity);
    g_nav_mesh = new NavMesh;
    LevelPath path{.name = StringId("path"), .lines = std::vector<std::vector<Vector3>>(1, std::vector<Vector3>(2)), .narrow = {}};
    ModelObject& object = *new ModelObject;
    auto& materials = *new std::array<resource::ModelMaterial, 3>;
    object.m_materials.reserve(3);
    for (uint32_t i = 0; i < 3; ++i) {
        materials[i].name = kMaterials[i], object.m_materials.emplace_back().m_from = &materials[i];
        object.m_materials[i].take_file_colors();
        for (int slot = 0; slot < 3; ++slot) object.set_mix_color(i, slot, {1, 1, 1, 1});
    }
    for (const char* const each : kParts) object.m_ids.push_back({StringId(each), true});
    HeldModel& held = *new HeldModel;
    held.m_object.m_item->m_drawn = &object, held.m_object.m_shown = true;
    CEntity& entity = *new CEntity;
    CEntity& player = *new CEntity;
    auto& settings = *new CCharClassGammaAIComponent;
    auto& moves_settings = *new CCharClassGammaMovement;
    settings.set_defaults(), settings.after_reading(), settings.add_attacks();
    settings.m_frozen_for = 20;
    settings.m_landing.m_action = StringId("landing"), settings.m_takeoff.m_action = StringId("takeoff");
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        auto& ai = *new Gamma;                       // they stay, as an entity's parts may be held
        auto& moves = *new Moves;
        Moves hers;
        CEnemyLifeComponent life;
        CAnimationComponent& animation = *new CAnimationComponent;
        CModelUpdaterComponent& model = *new CModelUpdaterComponent;
        CScriptComponent script;
        CFXComponent& effects = *new CFXComponent;
        Navigation navigation;
        Part part;
        CCollisionComponent colliders;
        colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
        ai.take_settings(&settings, false), moves.take_settings(&moves_settings, false);
        for (CComponent* const each : {static_cast<CComponent*>(&ai), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&life), static_cast<CComponent*>(&animation), static_cast<CComponent*>(&model), static_cast<CComponent*>(&script),
                                       static_cast<CComponent*>(&effects), static_cast<CComponent*>(&navigation), static_cast<CComponent*>(&part), static_cast<CComponent*>(&colliders)})
            each->entity = &entity;
        const auto floats = floats_of(ai);
        const auto flags = flags_of(ai);
        const auto whole = whole_of(ai);
        for (float* const each : floats) *each = in.real();
        for (bool* const each : flags) each ? void(*each = in.next()) : void(ai.m_valve_reason = CGammaAIComponent::ValveReason(in.next()));
        for (int32_t* const each : whole) *each = int32_t(in.next());
        for (float* const each : {&settings.m_least_until_landing, &settings.m_most_until_landing, &settings.m_least_until_takeoff, &settings.m_most_until_takeoff, &settings.m_least_more_until_takeoff, &settings.m_most_more_until_takeoff,
                                  &settings.m_least_until_flight, &settings.m_most_until_flight, &settings.m_flees_of_damage, &settings.m_thaws_for_held, &settings.m_thaws_at_once_chance, &settings.m_death_impulse, &settings.m_core_protected_on_ground,
                                  &settings.m_core_protected_flying, &settings.m_hit_speed, &settings.m_hit_speed_for, &settings.m_stagger_damage, &settings.m_stagger_pause, &settings.m_missile_sound_chance})
            *each = in.real();
        has = in.next();
        settings.m_missile_sound_1 = settings.m_missile_sound_2 = StringId(is(kSounds) ? "cry" : "");
        const uint32_t on = in.next();
        const auto state = CEnemyMovement::State(in.next());
        const float x = in.real(), y = in.real(), her_x = in.real(), her_y = in.real(), delta = in.real();
        moves_settings.motion_speed = in.real();
        const auto at = int32_t(in.next());
        const float length = in.real(), turned = in.real();
        const auto first = int32_t(in.next()), second = int32_t(in.next()), third = int32_t(in.next());
        drawn = {third, second, first};
        entity.place.put_at({x, y, 0}), player.place.put_at({her_x, her_y, 0});
        entity.place.take_angles({0, turned, 0});
        entity.made_by = StringId("Point");
        std::vector<HeldEffect*> all;
        for (size_t i = 0; i < std::size(kEffects); ++i) {
            auto* const its = new HeldEffect;
            static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
            its->m_object.particles()->m_emits = true, its->m_object.m_on = on >> i & 1;
            all.push_back(its);
            if (i != 5 || is(kCovers)) effects.m_kept.push_back({.m_effect = its, .m_name = StringId(kEffects[i])});
        }
        entity.on = true, entity.waits_for_group = false, entity.was_turned = false;
        for (uint32_t i = 0; i < 3; ++i)
            for (int slot = 0; slot < 3; ++slot) object.set_mix_color(i, slot, {0.2f, float(0.1 * 1 + 0.2), float(0.1 * 2 + 0.2), float(0.1 * 3 + 0.2)});
        for (auto& each : object.m_ids) each.m_shown = true;
        model.m_held = is(kModel) ? &held : nullptr;
        script.m_name = String("LE_Gamma");
        if (is(kDead)) life.m_state = CLifeComponent::State::kDead;
        moves.has_states = true, moves.state = state, moves.in_air = is(kInAir), hers.in_air = is(kHerInAir);
        FollowingMode follows;
        NavigationMode stands(NavigationMode::Kind::kStand);
        follows.m_entity = stands.m_entity = &entity;
        path.lines[0] = {{crt::canonical(x + length), y, 0}, {-1000, y, 0}};
        follows.m_follow.path = &path, follows.m_at = at, follows.m_way = 1;
        navigation.m_mode = is(kFollows) ? static_cast<NavigationMode*>(&follows) : &stands;
        entity.ways = {}, player.ways = {};
        const auto way = [&entity](Way which, Has if_there, CComponent& its) { entity.ways[size_t(which)] = is(if_there) ? &its : nullptr; };
        way(Way::kAnimation, kAnimation, animation), way(Way::kFX, kFX, effects), way(Way::kMovement, kMovement, moves), way(Way::kEnemyMovement, kMovement, moves), way(Way::kLife, kLife, life), way(Way::kAINavigation, kNavigation, navigation), way(Way::kScript, kScript, script),
            way(Way::kCollision, kColliders, colliders);
        static_cast<CSpawnPointComponent&>(*point.entity.parts[0]).m_group = EntityHandle(is(kGroup) ? &group.entity : nullptr);
        entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kAIAttack)] = &part;
        player.ways[size_t(Way::kMovement)] = is(kHerMovement) ? &hers : nullptr;
        lists.m_player = EntityHandle(is(kTarget) ? &player : nullptr);
        if (is(kValve)) ai.m_valve = EntityHandle(&entity), ai.m_valves.push_back(ai.m_valve);
        for (float& each : ai.m_own_color) each = 0.5f;
        g_nav_mesh->m_floors.clear();
        if (what == "sight") {
            NavFloors its;
            its.m_name = StringId("Group");
            while (in.more()) {
                NavFloors::Floor floor;
                floor.m_from.x = in.real(), floor.m_from.y = in.real(), floor.m_to.x = in.real(), floor.m_to.y = in.real();
                its.m_floors.append(floor);
            }
            if (is(kFloors)) g_nav_mesh->m_floors.append(its);
            (ai.*function_of(Seeing{}))(delta);
        } else if (what == "flight") {
            ai.step_until_flight(delta);
        } else if (what == "landing") {
            ai.step_until_landing(delta);
        } else if (what == "takeoff") {
            ai.step_until_takeoff(delta);
        } else if (what == "covers") {
            (ai.*function_of(Covers{}))(delta);
        } else if (what == "thaws") {
            (ai.*function_of(Thaws{}))(in.next());
        } else if (what == "hurt") {
            Hit hit;
            hit.m_kinds = in.next(), hit.m_damage = in.real();
            const uint32_t which = in.next();
            colliders.m_rows[0].m_kind = StringId(which == 1 ? "core" : "back");
            hit.m_touched = which ? colliders.m_rows[0].m_collider.get() : nullptr;
            ai.was_hurt(hit);
            std::printf("turned %x\n", bits(entity.place.angles().y));
        } else if (what == "ended") {
            const std::string which = in.text();
            const uint32_t flying = in.next();
            CCharClassAttack its;
            its.m_flying = CCharClassAttack::Flying(flying % 3);
            CAttack* const attack = which == "landing" ? static_cast<CAttack*>(&ai.m_landing) : which == "takeoff" ? static_cast<CAttack*>(&ai.m_takeoff) : which == "other" ? static_cast<CAttack*>(&ai.m_ram) : nullptr;
            if (attack) attack->m_its = flying < 3 ? &its : nullptr;
            ai.attack_ended(attack);
        } else if (what == "changed") {
            ai.movement_changed();
        } else if (what == "let_go") {
            ai.hold_ends();
        } else if (what == "path") {
            std::printf("may %d\n", ai.may_change_path());
        } else if (what == "dies") {
            Hit hit;
            hit.m_contact.m_says = in.next(), hit.m_contact.m_toward = {in.real(), 0, 0}, hit.m_contact.m_toward.y = in.real();
            ai.died(hit);
        } else {
            if (what == "begins") {
                static_cast<CSpawnGroupComponent&>(*group.entity.parts[0]).m_arena = StringId(is(kArena) ? "Cave" : "");
                g_game->m_board.~Blackboard();
                new (&g_game->m_board) Blackboard;
                if (is(kKept)) g_game->m_board.set(section_of_level(), StringId("Arena_Cave_IgnoreTargetLife"), true);
                ai.begin_play();
                if (is(kAnimation)) std::puts("is told");
            } else {
                const float kept[] = {ai.m_since_hurt, ai.m_since_attack, ai.m_cries_in, ai.m_cry_pause, ai.m_unreached_for};
                const int32_t turns = ai.m810;
                ai.renew();                          // what every boss has of it isn't compared
                ai.m_since_hurt = kept[0], ai.m_since_attack = kept[1], ai.m_cries_in = kept[2], ai.m_cry_pause = kept[3], ai.m_unreached_for = kept[4], ai.m810 = turns;
            }
            std::printf("valves %zu %d own color", ai.m_valves.size(), ai.valve() != nullptr);
            for (const float each : ai.m_own_color) std::printf(" %x", bits(each));
            std::puts("");
        }
        std::printf("floats");
        for (const float* const each : floats) std::printf(" %x", bits(*each));
        std::printf("\nflags");
        for (const bool* const each : flags) std::printf(" %d", each ? int(*each) : int(ai.m_valve_reason));
        for (const int32_t* const each : whole) std::printf(" %x", uint32_t(*each));
        std::printf("\nmoves %d %d %x %x %x left %zu\neffects", int(moves.state), moves.in_air, bits(moves.speed.x), bits(moves.speed.y), bits(moves.speed.z), drawn.size());
        for (size_t i = 0; i < all.size(); ++i) {
            EffectObject& its = all[i]->m_object;
            if (i == 5 && !is(kCovers)) std::printf(" -");
            else std::printf(" %d%d%d", its.m_on, its.particles()->m_emits, static_cast<EffectInPass&>(its).m_off_at_end);
        }
        std::printf("\nmix");
        for (uint32_t i = 0; i < 3; ++i)
            for (int one = 0; one < 4; ++one) std::printf(" %x", bits(object.m_materials[i].m_mix[i == 2 ? 2 : 0][one]));
        std::printf(" parts %d %d calls ", object.m_ids[0].m_shown, object.m_ids[1].m_shown);
        for (const char* const each : {"OnFrozenEnd", "OnFrozenStart"})
            if (std::ranges::count(script.m_missing, name_hash((std::string("LE_Gamma.") + each).c_str()))) std::printf("%s", each);
        std::puts("\n.");
        std::fflush(stdout);
    }
}
