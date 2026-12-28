#include "game/world/bomb_fan.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

constinit CClass CCharClassBombFanComponent::s_class = a_class<CCharClassBombFanComponent, CCharClassComponent>("CCharClassBombFanComponent");
constinit CClass CBombFanComponent::s_class = a_class<CBombFanComponent, CComponent>("CBombFanComponent");

void CCharClassBombFanComponent::declare(Declare<CCharClassBombFanComponent>& d) { d.field<&CCharClassBombFanComponent::m_length>("m_fFanAreaLength", 3.0f); }

void CBombFanComponent::declare(Declare<CBombFanComponent>& d) {
    d.function<&CBombFanComponent::set_working>("SetIsWorking");
    d.field<&CBombFanComponent::m_wind>("m_sWindFX", "wind");
}

static const StringId& fan_loop() { static const StringId kLoop("props/fan/fan_loop.wav"); return kLoop; }   // @ 0x007469D4

void CBombFanComponent::hum() {
    if (!sound_is_heard(m_hums)) m_hums = sound_of(*entity, fan_loop(), {.volume = 0.5f, .near = 200, .far = 900, .pitch = 1, .fade_in = 0.6f, .loops = true});
}

void CBombFanComponent::pre_begin_play() {
    const Matrix stands = entity->place.matrix();
    m_way = {stands.rows[0][2], stands.rows[1][2]};
    m_side = {stands.rows[0][1], stands.rows[1][1]};
    const Vector3 at = entity->place.place();
    entity->place.put_at({canonical(at.x + 0.0f), canonical(at.y + 0.0f), canonical(at.z + 52.0f)});
    entity->was_placed = true;
    set_working(m_works);
}

void CBombFanComponent::set_working(bool on) {
    m_works = on;
    if (on) hum();
    else end_sound_of(*entity, fan_loop(), 0.6f), m_hums = 0;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) on ? effects->enable(m_wind, true, true) : effects->activate(m_wind, false, true);
    const auto drawn = entity->way(Way::kModelUpdater) ? entity->way(Way::kModelUpdater)->drawn_model() : nullptr;
    if (!drawn) return;
    static const StringId kMaterials[] = {StringId("MP_FXModelMtl02_Wind_00"), StringId("MP_StandardMtl00_01")};
    for (const StringId& material : kMaterials)
        for (uint32_t which = 0; which < 3; ++which) drawn->set_mix_color(material, which, {1, 1, 1, on ? 1.0f : 0.0f});
}

// A bomb before it is drawn in, the faster the nearer it is, and to its middle. Its time begins again in each step, so it doesn't go off.
void CBombFanComponent::step(float delta) {
    if (!m_works) return;
    hum();
    const ScenarioEntities* const level = game_entities().m_scenario;
    if (!level) return;                              // FIX (A): the original goes on without one
    const float reach = canonical(static_cast<const CCharClassBombFanComponent&>(*settings).m_length + 20.0f);
    for (CBombMovement* const bomb : level->m_bombs) {
        if (!bomb->enabled()) continue;
        const Vector3 here = entity->place.place(), there = bomb->entity->place.place();
        const Vector2 off{canonical(there.x - canonical(here.x - canonical(m_way.x * 20.0f))), canonical(there.y - canonical(here.y - canonical(m_way.y * 20.0f)))};
        const float aside = canonical(canonical(m_side.x * off.x) + canonical(m_side.y * off.y)), ahead = canonical(canonical(m_way.x * off.x) + canonical(m_way.y * off.y));
        const float far_aside = std::abs(aside);
        if (whole(far_aside) > whole(50.0f)) continue;
        if (std::bit_cast<uint32_t>(ahead) > std::bit_cast<uint32_t>(-100.0f) || !(ahead < reach)) continue;
        if (!(ahead > 0)) {
            swallow(*bomb);
            continue;
        }
        bomb->m_waited = bomb->m_stayed = 0;
        const float share = canonical(ahead / reach), nearness = canonical(1.0f - share);
        const float pull = canonical(1000.0f + canonical(4000.0f * (nearness <= 0 ? 0.0f : nearness >= 1.0f ? 1.0f : nearness)));
        Vector2 speed{canonical(bomb->speed.x + canonical(canonical(-m_way.x * pull) * delta)), canonical(bomb->speed.y + canonical(canonical(-m_way.y * pull) * delta))};
        if (whole(far_aside) > whole(0.5f)) {
            const float from_far = canonical(1.0f - nearness);
            const float asks = canonical(canonical(canonical(1.0f - canonical(from_far * from_far)) * 8.0f) * delta), part = crt::le_or_nan(asks, 1.0f) ? asks : 1.0f;
            const float then = whole(part) >= whole(1.0f) ? 0.0f : part < 0 ? aside : canonical(canonical(canonical(1.0f - part) * aside) + canonical(0.0f * part));
            const float more = canonical(canonical(canonical(then - aside) / delta) - canonical(canonical(speed.x * m_side.x) + canonical(speed.y * m_side.y)));
            speed = {canonical(speed.x + canonical(m_side.x * more)), canonical(speed.y + canonical(m_side.y * more))};
        }
        bomb->set_speed({speed.x, speed.y, 0});
        bomb->m_turns = canonical(speed.x * -0x1.015bfap-6f);   // -0.0157
    }
}

void CBombFanComponent::swallow(const CBombMovement& bomb) const {
    static const StringId kBomb("actors/props/fan/fx/explosion.bcptl"), kPowerBomb("actors/props/fan/fx/powerexplosion.bcptl");
    game_entities().delete_later(*bomb.entity);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnBombSwallowed");
    const bool is_power_bomb = dynamic_cast<const CPowerBombMovement*>(&bomb) != nullptr;
    shared_effects().fire(is_power_bomb ? kPowerBomb : kBomb, entity->place.place(), entity->place.angles(), entity->drift_factor, {1, 1, 1});
}

}  // namespace msr::game
