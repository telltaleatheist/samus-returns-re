#include "game/world/death_scene.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/boss_ai.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/trigger_component.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kQuarter = 0x1.921fb6p+0f;
constexpr float kNearEnough = 0.1f;

template <class Part> Part* part_of(const CEntity& entity, Way which) { return dynamic_cast<Part*>(entity.way(which)); }

// The original has one class for both.
const Scenario* level() { return static_cast<const Scenario*>(game_entities().m_scenario); }

Bounds3 usual_box(const CEntity& entity) {
    auto* const moves = part_of<CCharacterMovement>(entity, Way::kMovement);
    const Collider* const its = moves ? moves->usual_collider() : nullptr;
    return its && its->m_shape ? its->m_shape->box(its->m_shape->m_place) : Bounds3{};   // FIX (A): the original reads through null without them
}

Vector3 angles_now(const CEntity& entity) {
    ObjectPlace place = entity.place;                // asking for them may have it find them
    return place.angles();
}

bool is_near(const Vector3& a, const Vector3& b) {
    return plane::near(a.x, b.x, kNearEnough) && plane::near(a.y, b.y, kNearEnough) && plane::near(a.z, b.z, kNearEnough);
}

// Whether the player is in something that harms who is in it. @ 0x005BE634
bool is_in_harm() {
    const Scenario* const here = level();
    if (!here) return false;
    for (const EntityPointer& each : here->m_triggers) {
        const CEntity* const its = each.get();
        auto* const trigger = its ? part_of<CTriggerComponent>(*its, Way::kTrigger) : nullptr;
        if (trigger && trigger->harms() && trigger->touches(StringId(), nullptr)) return true;
    }
    return false;
}

// All that flies about is the player's.
bool only_hers_fly() {
    const Scenario* const here = level();
    if (!here) return true;
    for (const auto* const list : {&here->m_inside, &here->m_unlisted})
        for (const EntityPointer& each : *list) {
            const CEntity* const its = each.get();
            if (its && part_of<CProjectileMovement>(*its, Way::kMovement) && side_of(*its) != Side::kPlayers) return false;
        }
    return true;
}

// The edge beside that one of the floor: the one before it, or the one after it. False where an open floor ends.
bool edge_beside(const Polygon& floor, uint32_t edge, bool after, uint32_t* beside) {
    const uint32_t edges = plane::edges_of(floor);
    if (!floor.m_closed && (after ? edges <= edge + 1 : edge == 0)) return false;
    *beside = after ? (edges == edge + 1 ? 0 : edge + 1) : (edge == 0 ? edges : edge) - 1;
    return true;
}

Vector2 upward_of(const Polygon& floor, uint32_t edge) {
    const plane::Edge its = plane::edge_of(floor, edge);
    return plane::left_of(plane::minus(its.to, its.from));
}

// From 0 at `from` up to `most` at `to`.
float part_of_score(float value, float from, float to, float most) {
    const float share = canonical(canonical(value - from) / canonical(to - from));
    return canonical(canonical(most * (share <= 0 ? 0.0f : share >= 1 ? 1.0f : share)) + 0.0f);
}

}  // namespace

DeathRange death_range(const CEntity& her, const CEntity& creature) {
    constexpr float kBetween = 310, kMore = 300;     // at 0x003C1458, 0x003C1460
    const auto& settings = CTunableADNScannerUserComponent::s_tunable;
    const Bounds3 hers = usual_box(her), its = usual_box(creature);
    const auto half = [](float least, float most) { return canonical(canonical(most - least) * 0.5f); };
    DeathRange range;
    range.m_least = {canonical(canonical(kBetween + half(hers.least.x, hers.most.x)) + half(its.least.x, its.most.x)),
                     canonical(half(hers.least.y, hers.most.y) + half(its.least.y, its.most.y)), canonical(half(hers.least.z, hers.most.z) + half(its.least.z, its.most.z))};
    if (crt::le_or_nan(range.m_least.x, settings.min_travel_distance_x)) range.m_least.x = settings.min_travel_distance_x;
    const float most = canonical(range.m_least.x + kMore);
    range.m_most.x = most > settings.max_travel_distance_x ? most : settings.max_travel_distance_x;
    return range;
}

bool has_room_ahead(const CEntity& creature, const DeathPlaces& places) {
    constexpr float kFar = 100;                      // at 0x005BE628
    if (places.m_turns) return true;
    auto* const moves = part_of<CCharacterMovement>(creature, Way::kEnemyMovement);
    if (!moves || !g_level_shapes) return true;
    Collider* const its = moves->collider();
    if (!its || !its->m_shape) return true;          // FIX (A): the original reads through null
    const Vector2 way = plane::times(plane::over_length(plane::xy(moves->look)), kFar);
    return !g_level_shapes->m_space.test_way(moves->stopping_too, *its->m_shape, its->m_place, way, nullptr);
}

// FIX (A): without a player that moves the original reads through null.
bool has_floor(const DeathPlaces& places, bool where_she_is) {
    constexpr float kBelow = 200, kBeside = 95, kLevel = 0.001f;   // at 0x005BE0F4 and after it
    const CEntity* const player = game_entities().m_player.get();
    auto* const moves = player ? part_of<CPlayerMovement>(*player, Way::kMovement) : nullptr;
    if (!moves || !moves->enabled()) return false;
    if (dynamic_cast<const CSamusMovement*>(moves) ? action_has(*player, "Hang") : where_she_is) return false;
    bool is_good = true;
    Touch ground = moves->kept_touch;
    if (where_she_is) is_good = !moves->in_air;
    else moves->drop_from(places.m_hers, kBelow, &is_good, &ground);
    const Collider* const under = ground.m_collider.get();
    const auto* const floors = is_good && under ? dynamic_cast<const PolygonsShape*>(&*under->m_shape) : nullptr;
    const uint32_t which = ground.m_edge >> 16 & 0x7FFF, edge = ground.m_edge & 0xFFFF;
    if (floors && which < floors->m_polygons.size()) {
        const Polygon& floor = floors->m_polygons.begin()[which];
        if (edge >= floor.m_corners.size()) return false;   // FIX (A): the original reads outside the polygon
        const plane::Edge stands_on = plane::edge_of(floor, edge);
        const float toward = canonical(places.m_its.x - places.m_hers.x), at = ground.m_contact.m_at.x;
        const auto is_beside = [&](const Vector2& end) { return std::fabs(canonical(end.x - at)) < kBeside; };
        uint32_t next = 0;
        // First the side where the creature is: no wall. A floor's edges go from the right to the left.
        if (is_beside(toward > 0 ? stands_on.from : stands_on.to) && edge_beside(floor, edge, toward < 0, &next))
            is_good = !plane::near(upward_of(floor, next).y, 0, kLevel) && !is_in_harm();
        // Then the other one: no wall that faces away from the creature.
        if (is_good && !is_beside(toward > 0 ? stands_on.to : stands_on.from)) {
            is_good = !is_in_harm();
        } else if (is_good && edge_beside(floor, edge, toward > 0, &next)) {
            const Vector2 up = upward_of(floor, next);
            is_good = !(plane::near(up.y, 0, kLevel) && crt::gt_or_nan(0, canonical(up.x * toward))) && !is_in_harm();
        }
    }
    return is_good && (!where_she_is || only_hers_fly());
}

DeathFit fit_of(const CEntity& creature, const DeathRange& range, const DeathPlaces& places, bool where_she_is) {
    DeathFit fit;
    const auto fails = [&fit](uint32_t by) { fit.m_problems |= by, fit.m_is_good = false; };
    const float x = canonical(places.m_its.x - places.m_hers.x);
    fit.m_side = x < 0 ? -1.0f : 1.0f;
    fit.m_apart = {std::fabs(x), std::fabs(canonical(places.m_its.y - places.m_hers.y)), std::fabs(canonical(places.m_its.z - places.m_hers.z))};
    fit.m_is_good = true;
    if (where_she_is) {
        const CCameraComponent* const camera = game_camera(game_entities());
        const CCameraCtrl* const first = camera ? camera->first() : nullptr;
        if (!first || first->get_class() != &CBossCameraCtrl::s_class) fails(DeathFit::kOtherCamera);
    }
    if (fit.m_is_good && !has_room_ahead(creature, places)) fails(DeathFit::kNoRoom);
    if (!(range.m_least.x <= fit.m_apart.x)) fails(DeathFit::kNear);
    else if (range.m_most.x < fit.m_apart.x) fails(DeathFit::kFar);
    if (fit.m_is_good && !has_floor(places, where_she_is)) fails(DeathFit::kNoFloor);
    return fit;
}

float score_of(const DeathRange& range, const DeathPlaces& now, const DeathPlaces& there) {
    constexpr float kFarthest = 1.6e7f, kFits = 10000;   // squared; and at 0x005BE8B4
    const float x = canonical(there.m_its.x - there.m_hers.x), y = canonical(there.m_its.y - there.m_hers.y), z = canonical(there.m_its.z - there.m_hers.z);
    const float squared = canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z));
    if (std::bit_cast<int32_t>(squared) >= std::bit_cast<int32_t>(kFarthest)) return 0;
    const float apart = std::fabs(x), up = std::fabs(canonical(now.m_hers.y - there.m_hers.y));
    const bool same_side = (canonical(now.m_its.x - now.m_hers.x) >= 0) == (x >= 0);
    float score = apart >= range.m_least.x && apart <= range.m_most.x ? kFits : 0;
    if (apart >= range.m_least.x && same_side) score = canonical(score + kFits);
    score = canonical(score + part_of_score(std::fabs(canonical(now.m_hers.x - there.m_hers.x)), 10000, 0, 50000));   // from 0x006C552C on
    score = canonical(score + part_of_score(up, 1000, 250, 50000));
    return canonical(score + part_of_score(up, 250, 0, 100));
}

// Left out: the ground below where she is, which the original looks for and doesn't use.
DeathPlaces best_landmark(const CEntity& her, const char* group, const DeathRange& range, const DeathPlaces& now) {
    static const char kUsual[] = "LM_ADNScanner_Samus";
    constexpr float kBelow = 1000;                   // at 0x005BEC9C
    DeathPlaces best = now;
    const Scenario* const here = level();
    auto* const moves = part_of<CPlayerMovement>(her, Way::kMovement);
    if (!here || !moves) return best;                // FIX (A): the original reads through null
    const Bounds3 box = usual_box(her);
    const float height = canonical(box.most.y - box.least.y);
    float most = -1;
    const auto look_at = [&](const LevelPoint& each) {
        DeathPlaces there;
        there.m_hers = moves->drop_from({canonical(each.at.x + 0.0f), canonical(each.at.y + height), canonical(each.at.z + 0.0f)}, kBelow, nullptr, nullptr);
        there.m_its = now.m_its;
        const float score = score_of(range, now, there);
        if (score > most) most = score, best = there;
    };
    std::vector<StringId> names;
    if (*group) names = script::names_from("ADN.GetCurrentScenarioSpawnGroupDNAScanLandmarks", {group});
    for (const StringId& name : names)
        if (const LevelPoint* const its = find(here->m_points, name)) look_at(*its);
    if (!names.empty()) return best;
    for (const LevelPoint& each : here->m_points)
        if (!std::strncmp(each.name.c_str(), kUsual, sizeof kUsual - 1)) look_at(each);
    return best;
}

// Where they are is tried first, then the same with the creature turned around, then the landmarks, with which it always ends.
// Left out: when they are too near to each other the original looks for the end of a way that goes nowhere (0x005BD8E8), first for her, then for it, and so finds the place where they are.
bool find_places(const CEntity& her, const CEntity& creature, const char* group, DeathPlaces& places, DeathFit& fit) {
    enum : uint32_t { kMovedHer = 1, kMovedIt = 2, kLandmarks = 4, kTurned = 8 };
    constexpr uint32_t kElsewhere = DeathFit::kFar | DeathFit::kNoFloor | DeathFit::kNotKnown | DeathFit::kOtherCamera;
    const DeathRange range = death_range(her, creature);
    const CEntity* const player = game_entities().m_player.get();
    DeathPlaces now;
    now.m_hers = player ? player->place.place() : her.place.place();
    auto* const moves = part_of<CPlayerMovement>(her, Way::kSamusMovement);
    if (player && player->way(Way::kMorphBallMovement) && moves) {   // where she would be in the ball's place
        const Vector3 more = from_samus_to_ball(game_entities(), *moves);
        now.m_hers = {canonical(now.m_hers.x - more.x), canonical(now.m_hers.y - more.y), canonical(now.m_hers.z - more.z)};
    }
    now.m_its = creature.place.place();
    places = now;
    places.m_she_stays = true;
    uint32_t tried = 0;
    bool moved = false, again = true;
    const auto goes_elsewhere = [&] { places.m_from_afar = places.m_she_stays = false, moved = true; };
    while (again) {
        again = false;
        fit = fit_of(creature, range, places, true);
        if (fit.m_is_good) return true;
        if (fit.m_problems & kElsewhere || (tried & (kMovedHer | kMovedIt | kLandmarks)) == (kMovedHer | kMovedIt)) {
            if (!(tried & kLandmarks)) {
                tried |= kLandmarks;
                places = best_landmark(her, group, range, now);
                if (moved || fit.m_problems & (DeathFit::kNear | DeathFit::kOtherCamera)) goes_elsewhere();
                else places.m_from_afar = places.m_she_stays = true;
                fit = fit_of(creature, range, places, false);
                if (fit.m_problems & DeathFit::kNoRoom) places.m_turns = true;
                fit.m_is_good = true;
            }
        } else if (fit.m_problems & DeathFit::kNoRoom && !(tried & kTurned)) {
            tried |= kTurned, again = true;
            goes_elsewhere();
            places.m_turns = true;
        }
        if (fit.m_problems & DeathFit::kNear) {
            if (!(tried & kMovedHer)) tried |= kMovedHer, again = true, goes_elsewhere();
            else if (!(tried & kMovedIt)) tried |= kMovedIt, again = true, places.m_from_afar = false;
        }
        if (fit.m_is_good) return true;
    }
    return false;
}

void show_death(CEntity& her, CEntity& creature, const DeathPlaces& places, const DeathFit& fit) {
    if (!is_near(places.m_its, creature.place.place())) creature.put_at(places.m_its);
    if (!places.m_she_stays) move_her(her, &creature, places, fit);
    play_death_camera(creature, places);
}

void move_her(CEntity& her, CEntity* creature, const DeathPlaces& places, const DeathFit& fit) {
    const float angle = canonical(fit.m_side * kQuarter);
    if (CAnimationComponent* const plays = animation_of(her)) plays->forget_motion();
    CEntity* const player = game_entities().m_player.get();
    auto* const hers = player ? part_of<CPlayerMovement>(*player, Way::kPlayerMovement) : nullptr;
    if (hers && !is_near(places.m_hers, her.place.place())) hers->stand_at(places.m_hers);
    if (player && !plane::near(angle, angles_now(*player).y, kNearEnough)) player->face({0, angle, 0});
    auto* const its = creature && places.m_turns ? part_of<CMovementComponent>(*creature, Way::kEnemyMovement) : nullptr;
    if (!its) return;
    Vector3 angles = angles_now(*creature);
    angles.y = angles.y > 0 ? -kQuarter : kQuarter;
    creature->face(angles);
    const Vector3 way{angles.y > 0 ? 1.0f : -1.0f, 0, 0};
    const float how_much = 0;
    its->ask_for(&way, &way, &how_much);
}

static const CCharClassBossAIComponent* settings_of(const CEntity& creature) {
    const auto* const ai = part_of<CAIComponent>(creature, Way::kAI);
    return ai ? dynamic_cast<const CCharClassBossAIComponent*>(ai->own()) : nullptr;
}

const DeathCameras::Camera* next_death_camera(const CEntity& creature, const DeathPlaces& places) {
    const CCharClassBossAIComponent* const its = settings_of(creature);
    const CCameraComponent* const camera = game_camera(game_entities());
    if (!its || !camera) return nullptr;
    if (const auto* const plays = dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()); plays && std::strstr(plays->m_file.c_str(), "death")) return nullptr;
    const DeathCameras& cameras = its->death_cameras(creature);
    return places.m_from_afar ? &cameras.m_from_afar : &cameras.m_close;
}

script::Properties death_camera_options(const CEntity& creature, const DeathCameras::Camera& which) {
    const DeathCameras& cameras = settings_of(creature)->death_cameras(creature);
    int32_t frame = which.m_frame;
    bool other_side = cameras.m_other_side;
    if (frame == -1) {                               // as far as its action is
        const CAnimationComponent* const plays = animation_of(creature);
        frame = 0;
        if (plays && plays->m_tree && plays->m_tree->plays("death", false)) {
            const float seconds = plays->seconds_in("Bottom"), frames = canonical(seconds * 30.0f), next = std::ceil(frames);
            frame = crt::to_s32(plane::near(frames, next, 0.01f) ? next : frames);
            if (std::bit_cast<int32_t>(seconds) > 0x34000000) {
                const Vector3 turned = angles_of(plays->motion_so_far(kMotionTurn));
                const auto is_none = [](float angle) { return plane::near(angle, 0, 1e-5f); };
                other_side ^= !(is_none(turned.x) && is_none(turned.y) && is_none(turned.z));
            }
        }
    }
    const CScriptComponent* const script = script_of(creature);
    DeathCameras::Camera from = which;
    from.m_frame = frame;
    DeathCameras its = cameras;
    its.m_other_side = other_side;
    return death_camera_options(its, from, std::string(script ? script->m_name.c_str() : "") + ".OnDeathCameraFinished");
}

script::Properties death_camera_options(const DeathCameras& cameras, const DeathCameras::Camera& which, const std::string& at_end) {
    script::Properties options;
    options.set(StringId("Duration"), -1.0f);
    if (!at_end.empty()) options.set(StringId("EndCallback"), at_end);
    options.set(StringId("ExitInterpStoringValues"), false);
    options.set(StringId("ExitInterpTime"), cameras.m_goes_for);
    options.set(StringId("ExitWantsToForceEntitiesInFOV"), false);
    options.set(StringId("HideGUI"), false);
    options.set(StringId("IniFrame"), which.m_frame);
    options.set(StringId("InitInterpFactor"), which.m_factor);
    options.set(StringId("InitInterpTime"), which.m_comes_for);
    options.set(StringId("InvertAng"), cameras.m_other_way);
    options.set(StringId("InvertSide"), cameras.m_other_side);
    options.set(StringId("RawChange"), !which.m_comes);
    options.set(StringId("ReplaceCurrentCameraAnimation"), true);
    options.set(StringId("ResetInterpOnPossess"), true);
    options.set(StringId("StartCallback"), std::string());
    options.set(StringId("UpdateGoalParamsOnExitInterpolation"), true);
    return options;
}

void play_death_camera(CEntity& creature, const DeathPlaces& places) {
    if (const DeathCameras::Camera* const which = next_death_camera(creature, places)) game_camera(game_entities())->play_file(death_camera_options(creature, *which), which->m_file, &creature);
}

}  // namespace msr::game
