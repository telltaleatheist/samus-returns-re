// A boss shows by the colors of its model how much of its life is gone, and flashes when it is hurt. docs/alpha.md, "Its colors by its life".
#include <algorithm>
#include <iterator>

#include "crt/arm_float.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/ball_movement.h"
#include "game/world/boss_ai.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/queen_ai.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr uint32_t kFlash = 1, kShows = 2;           // the second and the third of a material's colors

DrawnModel* model_of(const CEntity& entity) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    return drawn && drawn->model() ? drawn : nullptr;
}

}  // namespace

void CBossAIComponent::pre_begin_play() {
    static const StringId kNames[] = {
        StringId("MP_OmegaMtl00_00"), StringId("MP_OmegaMtl00_01"), StringId("MP_OmegaMtl00_02"), StringId("MP_OmegaMtl00_03"), StringId("MP_OmegaMtl00_04"),
        StringId("MP_OmegaMtl00_05"), StringId("MP_OmegaMtl00_06"), StringId("MP_OmegaMtl00_07"), StringId("MP_OmegaMtl00_1"),  StringId("MP_OmegaMtl00_2"),
        StringId("MP_OmegaMtl00_3"),  StringId("MP_OmegaMtl00_4"),  StringId("MP_OmegaMtl00_5"),  StringId("MP_OmegaMtl00_6"),  StringId("MP_OmegaMtl00_7")};   // 0x007810A8
    CBehaviorTreeAIComponent::pre_begin_play();
    DrawnModel* const drawn = model_of(*entity);
    if (!settings().m_shows_life || !drawn || !entity->way(Way::kLife)) return;
    m_shown_gone = -1.0f;
    m_colors_fade_for = 0;
    for (const StringId& name : kNames) {
        const int32_t found = drawn->model()->find_material(name);
        if (found < 0) continue;
        LifeColor& its = m_life_colors.emplace_back();
        its.m_material = uint32_t(found);
        drawn->mix_color(name, kShows, its.m_whole);
        drawn->set_mix_color(its.m_material, kFlash, {0, 0, 0, 0});
    }
}

// In 0x002E7284.
void CBossAIComponent::colors_begin_again() {
    m_flashes_for = m_flashed_for = 0;
    DrawnModel* const drawn = model_of(*entity);
    if (!settings().m_shows_life || !drawn || !entity->way(Way::kLife)) return;
    m_shown_gone = -1.0f;
    m_colors_fade_for = 0;
    for (const LifeColor& each : m_life_colors) drawn->set_mix_color(each.m_material, kShows, each.m_whole);
    show_flash(false);
}

void CBossAIComponent::step_colors(float delta, bool fades) {
    constexpr float kFadeFor = 0.75f;
    if (!fades) m_colors_fade_for = 0;
    else if (m_colors_fade_for > 0) m_colors_fade_for = std::max(canonical(m_colors_fade_for - delta), 0.0f);
    if (!settings().m_shows_life || !entity->way(Way::kAnimation) || action_has(*entity, "Ignore Color Change") || !model_of(*entity)) return;
    const float gone = life_gone(), before = m_shown_gone;
    if (before == gone) return;
    m_shown_gone = gone;
    if (fades && gone < before) m_colors_fade_for = kFadeFor;
    show_colors(gone, m_colors_fade_for, *entity);
}

// FIX (A): nothing on a model that isn't there or hasn't that material. The original reads through null, or behind its materials.
void CBossAIComponent::show_colors(float gone, float seconds, const CEntity& on) const {
    constexpr float kHardly = 0.001f;
    DrawnModel* const drawn = model_of(on);
    if (!drawn) return;
    const bool is_whole = !(canonical(gone - kHardly) > 0) && !(canonical(gone + kHardly) < 0);
    static const StringId kNewborn("alphanewborn");
    const bool is_newborn = entity->actor_class && entity->actor_class->name == kNewborn;
    for (const LifeColor& each : m_life_colors) {
        if (each.m_material >= drawn->model()->m_materials.size()) continue;
        const float (&whole)[4] = each.m_whole;
        float color[4] = {whole[0], whole[1], whole[2], whole[3]};
        if (!is_whole && is_newborn) {
            constexpr float kRed = 0.4f, kRest = 0.1f;
            const float left = gone < 0.5f ? follow_curve(canonical(gone * 2.0f), "i2") : 0.0f;
            if (gone > 0.5f) color[0] = canonical(whole[0] + canonical(canonical(canonical(kRed - whole[0]) * canonical(gone - 0.5f)) * 2.0f));
            color[1] = canonical(whole[1] + canonical(canonical(kRest - whole[1]) * gone));
            color[2] = canonical(kRest + canonical(canonical(whole[2] - kRest) * left));
        } else if (!is_whole) {
            const float left = follow_curve(gone, "i2");
            color[0] = canonical(canonical(1.0f - left) * 0.6f);
            color[1] = canonical(whole[1] - canonical(gone * whole[1]));
            color[2] = canonical(whole[2] * left);
        }
        if (seconds > 0) drawn->change_mix_color(each.m_material, kShows, color, seconds);
        else drawn->set_mix_color(each.m_material, kShows, color);
    }
}

void CBossAIComponent::color_as_own(const CEntity& other, float gone, float seconds) {
    if (gone < 0) {
        step_colors(0, false);
        gone = m_shown_gone;
    }
    show_colors(gone, seconds, other);
}

bool CBossAIComponent::flashes(float seconds) {
    if (!settings().m_shows_life) return false;
    if (m_flashes_for == 0) {
        m_flashed_for = 0;
        show_flash(true);
    }
    m_flashes_for = seconds;
    return true;
}

// On and off by turns, each as long as one flash of the settings of its life. In 0x002E941C.
void CBossAIComponent::step_flash(float delta) {
    if (!(m_flashes_for > 0)) return;
    m_flashed_for = canonical(m_flashed_for + delta);
    const CComponent* const life = entity->way(Way::kEnemyLife);
    const auto* const its = life ? dynamic_cast<const CCharClassEnemyLifeComponent*>(life->settings) : nullptr;
    if (its) show_flash(crt::to_s32(canonical(m_flashed_for / its->m_flash_for)) % 2 == 0);
    m_flashes_for = canonical(m_flashes_for - delta);
    if (m_flashes_for > 0) return;
    m_flashed_for = m_flashes_for = 0;
    show_flash(false);
}

void CBossAIComponent::show_flash(bool on) const {
    DrawnModel* const drawn = model_of(*entity);
    if (!drawn) return;
    for (const LifeColor& each : m_life_colors) drawn->set_mix_color(each.m_material, kFlash, {0, 0, 0, on ? 1.0f : 0.0f});
}

CBossAIComponent* last_boss() {
    const CEntity* const boss = game_entities().m_boss.get();
    return boss ? dynamic_cast<CBossAIComponent*>(boss->way(Way::kAI)) : nullptr;
}

bool CQueenAIComponent::flashes(float seconds) {
    const CEntity* const her = target_of(*entity);
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    return (ball && ball->is_inside_queen()) || CBossAIComponent::flashes(seconds);
}

}  // namespace msr::game
