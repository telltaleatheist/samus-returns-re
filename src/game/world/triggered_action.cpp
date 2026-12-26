#include "game/world/triggered_action.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/camera/camera_component.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"

namespace msr::game {
namespace {

void take(MemoryStream& given, String& to) {
    char text[MemoryStream::kText + 1];
    given.read_text(text);
    to.set(text);
}

void take(MemoryStream& given, bool& to) {
    uint8_t is = 0;
    if (given.read(&is, 1)) to = is != 0;
}

void take(MemoryStream& given, float& to) { given.read(&to, sizeof to); }

}  // namespace

void TriggeredAction::read(MemoryStream& given) {
    take(given, m_calls_another), take(given, m_whose), take(given, m_function), take(given, m_m34);
    take(given, m_camera), take(given, m_camera_at_once);
    take(given, m_level), take(given, m_scenario), take(given, m_start_point);
    m_no_impact = false;
    if (given.has_more()) {
        take(given, m_damage), take(given, m_kills), take(given, m_m91), take(given, m_impact);
        m_no_impact = m_impact == "None";
    }
    for (bool* const each : {&m_dies_by_action, &m_keeps_speed, &m_whatever})
        if (given.has_more()) take(given, *each);
    if (given.has_more()) {
        take(given, m_kind);
        m_kinds = damage_source_of(m_kind.c_str());
    }
    if (given.has_more()) take(given, m_grows);
    if (given.has_more()) take(given, m_first_damage), take(given, m_grows_for);
}

void TriggeredAction::carry_out(CEntity& on) {
    using crt::canonical;
    if (m_calls_another && *m_function.c_str()) log_once(std::string("A trigger doesn't call another's function yet: ") + m_function.c_str());
    if (*m_camera.c_str()) {                              // @ 0x001FA944
        CLogicCamera* const camera = find_level_camera(game_entities(), StringId(m_camera.c_str()));
        CCameraComponent* const shows = camera ? game_camera(game_entities()) : nullptr;
        if (shows) shows->show(*camera, m_camera_at_once, true, true);
    }
    if (*m_scenario.c_str()) log_once(std::string("A trigger doesn't load a scenario yet: ") + m_scenario.c_str());

    constexpr int32_t kLeast = 0x34000000;                // compared as whole numbers: 2 to the -23rd
    CLifeComponent* const life = life_of(on);
    if (!life || (!m_kills && std::bit_cast<int32_t>(m_damage) <= kLeast)) return;
    if (!m_kills) {
        Hit hit;
        hit.m_damage = m_damage;
        if (m_grows) {
            if (m_since == -1.0f) m_since = g_game->m_game_time;
            const float gone = canonical(g_game->m_game_time - m_since);
            if (m_grows_for > gone) hit.m_damage = canonical(canonical(canonical(canonical(m_damage - m_first_damage) * gone) / m_grows_for) + m_first_damage);
        }
        hit.m_by = m_of;
        hit.m_without_reaction = hit.m_without_turn = m_no_impact;
        hit.m_whatever = m_whatever;
        hit.m_kinds = m_kinds;
        life->hit(hit);
    } else if (m_keeps_speed) {
        auto* const moves = static_cast<CMovementComponent*>(on.way(Way::kPlayerMovement));
        const Vector3 speed = moves ? moves->speed : Vector3{0, 0, 0};
        life->die(false, false);
        if (moves) moves->set_speed(speed);
    } else {
        life->die(m_dies_by_action, false);
    }
}

}  // namespace msr::game
