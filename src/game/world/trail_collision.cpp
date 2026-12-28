#include "game/world/trail_collision.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/script_component.h"
#include "game/world/trail_attack.h"

namespace msr::game {

using crt::canonical;

constinit CClass CTrailCollision::s_class = a_class<CTrailCollision, CCollisionComponent>("CTrailCollision");

void CTrailCollision::renew() {
    m_age = m_lasts = 0;
    m_effect = StringId("");
    m_attack = nullptr;
}

// FIX (A): the attack hears of it only while its creature is there; the original calls it in any case.
void CTrailCollision::put_away() {
    turned_off();
    if (m_line_collider) remove(m_line_collider->m_name);
    m_line_collider = nullptr;
    m_line.m_corners.clear();
    m_speeds.clear();
    if (m_attack && m_creature) m_attack->is_over();
}

void CTrailCollision::show_line() {
    if (!m_line_collider) return;                    // FIX (A): of one that hasn't begun the original reads through null
    auto& shape = static_cast<PolygonsShape&>(*m_line_collider->m_shape);
    shape.m_polygons.clear();
    shape.m_polygons.append(m_line);
    shape.m_bounds_are_old = true;
    m_line_collider->m_bounds_are_old = true;
}

void CTrailCollision::begin(const StringId& name, const StringId& kind, uint16_t layers) {
    m_line.m_corners.clear();
    m_line.m18 = 0, m_line.m_closed = false;
    for (int i = 0; i < 2; ++i) m_line.m_corners.append({{0, 0}, 0});
    m_line.m_bounds_are_old = true;
    remove(name);
    m_line_collider = &add(name, kind, layers, "POLYCOLLECTION2D", true);
    show_line();
    m_speeds.assign(1, m_goes_at);
    if (!sound_is_heard(m_sound)) hum();
}

void CTrailCollision::hum() {
    script::Properties told;
    if (const CScriptComponent* const script = script_of(*entity)) told = script::properties_from((std::string(script->m_name.c_str()) + ".GetSoundProperties").c_str());
    const std::string file = told.get(StringId("sSoundId"), std::string("actors/tsumuri/tsumuri_gas_loop.wav"));
    m_fade_out = told.number(StringId("fFadeOutTime"), m_fade_out);
    m_sound = sound_of(*entity, StringId(file.c_str()), {.volume = told.number(StringId("fRelativeGain"), 0.3f), .near = told.number(StringId("fRadiusMinAtt"), 100), .far = told.number(StringId("fRadiusMaxAtt"), 1400),
                                                         .pitch = told.number(StringId("fPitch"), 1), .fade_in = told.number(StringId("fFadeInTime"), 0.3f), .loops = true});
}

void CTrailCollision::extend(const Vector2& to, bool corner) {
    if (corner) {
        m_line.m_corners.append({to, 0});
        m_line.m_bounds_are_old = true;
        m_speeds.push_back(m_goes_at);
    } else if (!m_line.m_corners.empty()) {
        m_line.m_corners.begin()[m_line.m_corners.size() - 1] = {to, 0};
        m_line.m_bounds_are_old = true;
    }
}

bool CTrailCollision::shorten(float by) {
    List<Polygon::Corner>& corners = m_line.m_corners;
    if (corners.size() < 2) return false;
    if (by < 0) {
        corners.clear();
        m_speeds.clear();
        return false;
    }
    const auto length = [](const Vector2& way) { return canonical(std::sqrt(way.x * way.x + way.y * way.y)); };
    Vector2 from = corners.begin()[0].at, way = plane::minus(corners.begin()[1].at, from);
    for (float far = length(way); far <= by; far = length(way)) {
        from = corners.begin()[1].at;
        for (uint32_t i = 1; i + 1 < corners.size(); ++i) corners.begin()[i] = corners.begin()[i + 1];
        corners.resize(corners.size() - 1);
        m_line.m_bounds_are_old = true;
        if (!m_speeds.empty()) m_speeds.pop_front();
        if (corners.size() < 2) return false;
        by = canonical(by - far);
        way = plane::minus(corners.begin()[1].at, from);
    }
    if (0 < by) {
        const float far = length(way);
        if (far != 0) {
            const float share = canonical(1.0f / far);
            way = {canonical(way.x * share), canonical(way.y * share)};
        }
        from = {canonical(from.x + canonical(way.x * by)), canonical(from.y + canonical(way.y * by))};
    }
    corners.begin()[0] = {from, 0};
    m_line.m_bounds_are_old = true;
    return true;
}

void CTrailCollision::step(float delta) {
    CCollisionComponent::step(delta);
    m_age = canonical(m_age + delta);
    if (goes()) {
        const float by = !m_speeds.empty() && 0 < m_speeds.front() ? canonical(m_speeds.front() * delta) : -1.0f;
        if (!shorten(by)) {
            auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
            const HeldEffect* const effect = effects ? effects->effect(m_effect) : nullptr;
            if (!(effect && effect->m_object.is_alive())) {
                end_sound(*entity, m_sound, m_fade_out);
                if (m_goes_with_it) game_entities().delete_later(*entity);
            }
        }
    }
    show_line();
}

}  // namespace msr::game
