#include "game/world/start_point.h"

#include <string>
#include <string_view>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/animation_component.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
#include "game/world/trigger_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CStartPointComponent::s_class = a_class<CStartPointComponent, CComponent>("CStartPointComponent");

namespace {

using Text = char[MemoryStream::kText + 1];

void read_text(MemoryStream& given, String& to) {
    Text text;
    given.read_text(text);
    to.set(text);
}

}  // namespace

void CStartPointComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    read_text(given, on_teleport);
    if (given.has_more()) read_text(given, camera);
    for (bool* const each : {&camera_at_once, &to_ground, &m5A}) {
        uint8_t is = 0;
        if (given.has_more() && given.read(&is, 1)) *each = is != 0;
    }
}

int32_t CStartPointComponent::call(FunctionCall& given) {
    static const StringId kOnTeleport("OnTeleport");
    if (!(given.function == kOnTeleport) || !given.m30) return CComponent::call(given);
    given.arguments.move_to(0);
    read_text(given.arguments, on_teleport);
    return 1;
}

// Left out: the message of a boss's checkpoint (0x001663E4).
void CStartPointComponent::arrived(CEntity& player) {
    if (auto* const its = dynamic_cast<CCharacterMovement*>(player.way(Way::kSamusMovement))) {
        if (!its->on_ground) its->on_ground = true, its->ground_changed();
        if (its->in_air) its->in_air = false, its->air_changed();
    }
    if (script_of(*entity) && *on_teleport.c_str()) {
        std::string function = on_teleport.c_str();            // without a dot one of the level's
        const auto* const scenario = static_cast<const Scenario*>(game_entities().m_scenario);
        if (function.find('.') == std::string::npos && scenario) function = std::string(scenario->m_name.c_str()) + "." + function;
        if (script::find_function(lua::g_state, function.c_str())) {
            script::push_object(lua::g_state, *entity);
            script::push_object(lua::g_state, player);
            script::call_pushed(lua::g_state, 2, function.c_str());
        }
    }
    if (*camera.c_str() && game_entities().m_scenario) {
        CLogicCamera* const wanted = find_level_camera(game_entities(), StringId(camera.c_str()));   // @ 0x001FA944
        if (CCameraComponent* const its = game_camera(game_entities()); wanted && its) its->show(*wanted, camera_at_once, true, true);
    }
    boss_checkpoints().arrived(entity->name);
}

Vector3 ground_under(const CEntity& entity, const Vector3& place) {
    if (!g_level_shapes) return place;               // FIX (A): the original reads through null
    SegmentShape down;
    down.m_from = {place.x, place.y};
    down.m_to = {place.x, canonical(place.y - 1000.0f)};
    NearestTouch ground(place);
    if (!g_level_shapes->m_space.test_shape(entity.m38 & 0xFFFF, down, scale_matrix(1, 1, 1), &ground)) return place;
    Vector3 at = ground.m_touch.m_contact.m_at;
    if (const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity.way(Way::kModelUpdater))) at.y = canonical(model->m_floor + at.y);
    return at;
}

Collider* put_at_start(CEntity& player, const CEntity& start, Space& cameras) {
    const Vector3 at = start.place.place();
    player.place.put_at(at);
    player.was_placed = true;
    if (auto* const its = dynamic_cast<CCollisionComponent*>(player.way(Way::kCollision))) its->place_all(true);
    return polygons_at(cameras, kCameraRed, {at.x, at.y}, nullptr);
}

void start_at(CEntity& player, CEntity& start) {
    static const StringId kStartPoint("STARTPOINT"), kDirX("DirX"), kViewDirX("ViewDirX");
    auto* const point = dynamic_cast<CStartPointComponent*>(start.part(kStartPoint));   // FIX (A): the original reads through null without one
    Vector3 at = start.place.place();
    if (point && point->to_ground) at = ground_under(player, at);
    player.put_at(at);
    const Vector3 angles = start.place.angles();
    player.face(angles);
    if (auto* const its = dynamic_cast<CMovementComponent*>(player.way(Way::kPlayerMovement))) {
        const float side = angles.y > 0 ? 1.0f : -1.0f;
        tell_movement(player, kDirX, side);
        tell_movement(player, kViewDirX, side);
        if (const ScenarioEntities* const level = game_entities().m_scenario)
            for (const EntityPointer& each : level->m_triggers)
                if (CEntity* const trigger = each.get()) static_cast<CTriggerComponent*>(trigger->way(Way::kTrigger))->m_player_was_there = false;
        its->stop(true);
    }
    if (point) point->arrived(player);
}

// Left out: the ground for one who doesn't play, whose movement's function for it isn't ported.
bool put_at_landmark(CEntity& entity, const char* landmark, const AtLandmark& how) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    const LevelPoint* const mark = level ? find(level->m_points, StringId(landmark)) : nullptr;
    if (!mark) return false;
    Vector3 at{canonical(mark->at.x + how.offset.x), canonical(mark->at.y + how.offset.y), canonical(mark->at.z + how.offset.z)};
    auto* const moves = dynamic_cast<CMovementComponent*>(entity.way(Way::kMovement));
    if (auto* const hers = dynamic_cast<CPlayerMovement*>(moves); how.to_ground && hers) at = hers->drop_from(at, 1000, nullptr, nullptr);
    entity.put_at(at);
    entity.face(mark->angles);
    if (g_minimap) g_minimap->m_jumps = true;
    if (moves) moves->look = moves->way = {crt::lt_or_nan(mark->angles.y, 0) ? -1.0f : 1.0f, 0, 0};
    if (how.stops && moves) {                        // @ 0x00592FB4
        moves->stop(true);
        if (CAnimationComponent* const its = animation_of(entity); its && !moves->in_air) its->play(StringId("relax"), -1.0f, 0);
    }
    if (const CCameraComponent* const camera = how.camera_too ? game_camera(game_entities()) : nullptr) camera->look_again_at_once();
    return true;
}

const CEntity* nearest_start_point(const ScenarioEntities& level, const Vector3& to) {
    const CEntity* nearest = nullptr;
    float least = 0x1.e43e92p+63f;
    for (const EntityPointer& each : level.m_inside) {
        const CEntity* const entity = each.get();
        if (!entity || !dynamic_cast<const CStartPointComponent*>(entity->part(StringId("STARTPOINT"))) || std::string_view(entity->name.c_str()).starts_with("ST_DEBUG_")) continue;
        const Vector3 at = entity->place.place();
        const float x = canonical(at.x - to.x), y = canonical(at.y - to.y), z = canonical(at.z - to.z);
        const float far = canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z));
        if (far < least) least = far, nearest = entity;
    }
    return nearest;
}

}  // namespace msr::game
