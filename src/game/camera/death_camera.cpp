#include "game/camera/death_camera.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/camera/boundary_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/reflection/declare.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CDeathCameraCtrl::s_class = a_class<CDeathCameraCtrl, CCameraCtrl>("CDeathCameraCtrl");

void CDeathCameraCtrl::begin(CameraObject& camera) {
    const CEntity* const player = game_entities().m_player.get();
    const Vector3 stands = camera.m_object.place();
    m_wanted.direction = {0, 0, -1};
    if (player) {
        const Vector3 at = player->place.place();
        const float x = canonical(at.x - stands.x), y = canonical(at.y - stands.y), z = canonical(at.z - stands.z);
        const float far = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
        const auto* const level_camera = static_cast<const CLogicCamera*>(m_level_camera.get());
        const float most = level_camera ? level_camera->min_extra_z_distance : kAway;
        const float away = far < most ? far : most;
        const Vector3& way = m_wanted.direction;
        m_wanted.position = {canonical(at.x - canonical(way.x * away)), canonical(at.y - canonical(way.y * away)), canonical(at.z - canonical(way.z * away))};
        // The one before it may have been pushed aside by the edge of a region.
        const CCameraCtrl* const before = m_part ? m_part->next() : nullptr;
        if (before && (before->m_name == StringId("METROID") || before->m_name == StringId("BOSS")) && before->get_class()->derives_from(&CCameraBoundaryCtrl::s_class)) {   // ours for BOSS isn't ported
            const Vector2& push = static_cast<const CCameraBoundaryCtrl*>(before)->m_push;
            m_wanted.position.x = canonical(m_wanted.position.x + push.x);
            m_wanted.position.y = canonical(m_wanted.position.y + push.y);
        }
    } else {
        m_wanted.position = stands;
    }
    CCameraCtrl::begin(camera);
    if (m_part) m_part->stop_shaking();              // FIX (A): the original asks without one too
}

bool CDeathCameraCtrl::is_over() const {
    const CEntity* const player = game_entities().m_player.get();
    const CLifeComponent* const life = player ? life_of(*player) : nullptr;   // FIX (A): the original reads through null for one without a life
    return !life || life->m_state != CLifeComponent::State::kDead;
}

}  // namespace msr::game
