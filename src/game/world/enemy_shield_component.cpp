#include "game/world/enemy_shield_component.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/engine/easing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/math/unit.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_shield.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CEnemyShieldComponent::s_class = a_class<CEnemyShieldComponent, CComponent>("CEnemyShieldComponent");

void CEnemyShieldComponent::declare(Declare<CEnemyShieldComponent>& d) { d.field<&CEnemyShieldComponent::m_factor>("m_fFractionOfHeatMultiplier", 1.0f); }

namespace {
constexpr int32_t kWhole = 0x3F800000;               // 1, compared as bits
int32_t whole(float value) { return std::bit_cast<int32_t>(value); }
}  // namespace

CEnemyShieldComponent* shield_of(const CEntity& entity) {
    static const StringId kShield("ENEMYSHIELD");
    return dynamic_cast<CEnemyShieldComponent*>(entity.part(kShield));
}

HitResult CEnemyShieldComponent::hit(const Hit& hit) {
    static const StringId kBreaks("actors/samus/wb_heatbreak.wav");
    m_was_hit = true;
    m_most = hit.m6C;
    if (m_heat < m_most) {
        m_heat = canonical(m_heat + canonical(canonical(m_most * hit.m70) * m_factor));
        if (m_most < m_heat) m_heat = m_most;
    }
    if (whole(m_heat) < kWhole) {
        m_is_through = false;
        return HitResult::kNoHarm;
    }
    if (!m_is_through && !look_at_sound(m_breaks)) m_breaks = sound_of(*entity, kBreaks, {.volume = 3, .near = 500, .far = 3000, .pitch = 1});
    m_is_through = true;
    return HitResult::kNothing;
}

// Yellow at half its heat, and then more and more red.
void CEnemyShieldComponent::glow(float share) {
    const float most = CTunableEnemyShield::s_tunable.max_color;
    float red = most, green;
    if (whole(share) < whole(0.5f)) red = green = canonical(canonical(most * share) * 2.0f);
    else green = canonical(most - canonical(canonical(canonical(share - 0.5f) * most) * 2.0f));
    CComponent* const updater = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    if (!drawn || !drawn->model()) return;
    for (uint32_t i = 0; i < drawn->model()->m_materials.size(); ++i) drawn->set_mix_color(i, 1, {unit(red), unit(green), unit(0), unit(1)});
}

void CEnemyShieldComponent::end_hum() {
    auto* const sounds = dynamic_cast<EntitySounds*>(entity->way(Way::kAudio));
    if (look_at_sound(m_hums) && sounds) sounds->stop_later(m_hums, 0, 0);
    m_hums = 0;
}

void CEnemyShieldComponent::step(float delta) {
    static const StringId kHums("generic/wboost_enemyheat.wav");
    constexpr float kDeadCools = 3.0f;
    const CTunableEnemyShield& all = CTunableEnemyShield::s_tunable;
    float share = 0;
    if (!is_frozen(*entity)) {
        share = follow_curve(m_heat, all.heat_curve.c_str());
        glow(share);
    }
    if (!(m_heat > 0)) return;
    if (whole(m_most) == kWhole && !look_at_sound(m_hums)) m_hums = sound_of(*entity, kHums, {.volume = 0.1f, .near = 500, .far = 1500, .pitch = 1.4f, .loops = true});
    const CLifeComponent* const life = life_of(*entity);
    m_heat = canonical(m_heat - canonical((life && life->is_dead() ? kDeadCools : all.heat_recovered_per_second) * delta));
    if (m_heat < 0 || whole(m_most) < kWhole) {
        if (m_heat < 0) m_heat = m_most = 0;
        end_hum();
    } else if (look_at_sound(m_hums)) {
        const float least = m_was_hit ? 0.4f : 0.0f, most = m_was_hit ? 1.8f : 0.6f;
        set_sound_loudness(m_hums, canonical(least + canonical(share * canonical(most - least))));
    }
    m_was_hit = false;
}

}  // namespace msr::game
