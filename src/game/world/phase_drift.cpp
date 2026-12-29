#include "game/world/phase_drift.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/picture_effects.h"
#include "game/menus/placement.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/boss_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/script_component.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using crt::canonical;

namespace {

const CTunableAbilityPhaseDisplacement& numbers() { return CTunableAbilityPhaseDisplacement::s_tunable; }

const StringId& sound_of_it() { static const StringId kIt("actors/samus/ener_timeloop.wav"); return kIt; }

}  // namespace

void show_drift(bool shown) { choose_picture_effect(shown ? PictureEffect::kPhaseDrift : PictureEffect::kBloom); }

constinit CClass CPhaseDisplacementComponent::s_class = a_class<CPhaseDisplacementComponent, CComponent>("CPhaseDisplacementComponent");

void CPhaseDisplacementComponent::declare(Declare<CPhaseDisplacementComponent>& d) {
    d.field<&CPhaseDisplacementComponent::m_factor>("m_fPhaseDisplacementFactor", 0.2f);
}

CPhaseDisplacementComponent::~CPhaseDisplacementComponent() { end(); }

void CPhaseDisplacementComponent::mode_changed(const String& previous, const String&) {
    if (previous == "INGAME") set_pitch_of_sounds(1);
}

void CPhaseDisplacementComponent::begin() {
    m_speed = {.now = m_factor, .from = 1, .to = m_factor};
    m_sounds = {.now = 1, .from = 1, .to = m_pitch, .whole = 0.2f};
    g_time_speed = m_speed.now;
    set_pitch_of_sounds(m_sounds.now);
    show_drift(true);
}

void CPhaseDisplacementComponent::Change::step(float delta) {
    passed = canonical(passed + delta);
    if (passed >= whole) {
        now = to;
        return;
    }
    const float share = canonical(passed / whole);
    now = canonical(from + canonical((share <= 1 ? share : 1.0f) * canonical(to - from)));
}

void CPhaseDisplacementComponent::go_on(float delta) {
    m_speed.step(delta);
    g_time_speed = m_speed.now;
    m_sounds.step(delta);
    set_pitch_of_sounds(m_sounds.now);
}

void CPhaseDisplacementComponent::end() {
    set_pitch_of_sounds(1);
    g_time_speed = 1;
    show_drift(false);
}

bool CPhaseDisplacementComponent::is_as_slow_as_it_gets() const {
    constexpr float kNear = 0x1.4f8b58p-17f;                 // 1e-5
    return canonical(m_speed.now - kNear) <= m_speed.to && canonical(m_speed.now + kNear) >= m_speed.to;
}

CAbilityPhaseDisplacement::CAbilityPhaseDisplacement(const AbilityKind& kind) : CAbility(kind) { renew(); }

Color CAbilityPhaseDisplacement::color() const { return {0.72f, 0.28f, 1, 1}; }

void CAbilityPhaseDisplacement::prepare() {
    static const StringId kPart("PHASEDISPLACEMENT");
    if (!m_slows) m_slows = dynamic_cast<CPhaseDisplacementComponent*>(whose().part(kPart));
}

void CAbilityPhaseDisplacement::renew() { m_price = numbers().energy_per_second; }

float CAbilityPhaseDisplacement::price_now() {
    using T = CTunableAbilityPhaseDisplacement;
    struct Row {
        StringId actor;
        float T::* price;
    };
    static const Row kRows[] = {
        {StringId("alpha"), &T::alpha_energy_per_second}, {StringId("alphaevolved"), &T::alpha_energy_per_second},
        {StringId("gamma"), &T::gamma_energy_per_second}, {StringId("gammaevolved"), &T::gamma_energy_per_second},
        {StringId("zeta"), &T::zeta_energy_per_second},   {StringId("zetaevolved"), &T::zeta_energy_per_second},
        {StringId("omega"), &T::omega_energy_per_second}, {StringId("omegaevolved"), &T::omega_energy_per_second},
        {StringId("queen"), &T::queen_energy_per_second}, {StringId("ridley"), &T::ridley_energy_per_second},
        {StringId("manicminerbot"), &T::manic_miner_bot_energy_per_second},
    };
    const CEntity* const boss = game_entities().m_boss.get();
    const auto* const ai = boss ? dynamic_cast<const CBossAIComponent*>(boss->way(Way::kAI)) : nullptr;
    if (ai && ai->m_fights)
        for (const Row& row : kRows)
            if (row.actor == boss->actor_class->name) return numbers().*row.price;
    return numbers().energy_per_second;
}

// The price goes to the one it should be by 3 in each step, however long that is.
void CAbilityPhaseDisplacement::step(float delta) {
    constexpr float kInAStep = 3;
    CAbility::step(delta);
    const float wanted = price_now();
    if (wanted > m_price) {
        m_price = canonical(m_price + kInAStep);
        if (wanted < m_price) m_price = wanted;
    } else {
        m_price = canonical(m_price - kInAStep);
        if (wanted > m_price) m_price = wanted;
    }
}

void CAbilityPhaseDisplacement::begin_unavailable() {
    turn_off(true);
    tell();
}

void CAbilityPhaseDisplacement::begin_active() {
    CAbility::begin_active();
    if (CScriptComponent* const script = script_of(whose()); script && m_states.before() != kUnavailable) script->call_own("OnAbilityPDBegin");
    m_has_begun = false;
}

void CAbilityPhaseDisplacement::step_active(float delta) {
    if (!m_slows) return;                                    // FIX (A): the original writes through null
    if (!m_has_begun) {
        if (std::bit_cast<int32_t>(m_seconds) < std::bit_cast<int32_t>(0.04f)) return;
        m_has_begun = true;
        m_slows->begin();
        if (sound_is_heard(m_hum)) set_sound_loudness(m_hum, 1), fade_sound_out(m_hum, 0, -1);   // the last one still fades: it stays
        else m_hum = begin_sound({.file = sound_of_it(), .repeats = true});
        return;
    }
    m_slows->go_on(delta);
    if (g_time_speed == 1.0f || !m_slows->is_as_slow_as_it_gets()) return;
    if (!g_sub_areas || g_sub_areas->crossing() != SubAreas::Crossing::kFaded) m_part->use_aeion(canonical(m_price * delta));   // FIX (A): the original makes the sub-areas' manager here if there is none
}

void CAbilityPhaseDisplacement::end_active() {
    if (!m_slows) return;
    m_slows->end();
    if (CScriptComponent* const script = script_of(whose()); script && m_states.soon() != kUnavailable) script->call_own("OnAbilityPDEnd");
    if (sound_is_heard(m_hum)) fade_sound_out(m_hum, 1, 0);
}

}  // namespace msr::game
