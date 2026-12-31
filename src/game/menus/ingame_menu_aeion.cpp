// The bar of Samus's Aeion in the HUD. docs/menus.md, "The HUD".
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/minimap/minimap.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/player_info.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

namespace {

constexpr const char* kRises = "gui/hud_energytuto.wav";               // of 0x00755594
constexpr float kFlareSeconds = 0.15f, kFlareShare = 0x1.aaaaa8p+2f;   // 1 / 0.15
constexpr float kSteps = 140, kStep = 0x1.d41d42p-8f;                  // of the bar's longest, 1 / 140
constexpr float kLongest = 0.4375f, kHeight = 0.05f, kTop = 0x1.110e46p-6f, kEnd = 0.015625f;
constexpr Color kYellow{1, 1, 0, 1};                                   // at 0x00794C64
constexpr Color kPale{0x1.2aaaap+0f, 0x1.2aaaap+0f, 0.5f, 0x1.55555p+0f};   // at 0x00794C74
constexpr Color kBright{1.5f, 1.5f, 1.5f, 2};                          // at 0x00794C84
constexpr Color kCostDark{0.2f, 0x1.111106p-1f, 0x1.55553ep-1f, 1};    // at 0x00794C94
constexpr Color kCostLight{0.3f, 0.8f, 1, 1};                          // at 0x00794CA4
constexpr Color kNoFlare{1, 1, 1, 0};                                  // at 0x00794CC4
constexpr Color kFullFlare{4, 3, 1, 2};                                // at 0x00794CD4

// Of a whole number of steps, and at least one if there is any.
float in_steps(float part) {
    const float whole = std::floor(0.5f + part * kSteps) * kStep;
    return part > 0 && std::bit_cast<int32_t>(whole) < std::bit_cast<int32_t>(kStep) ? kStep : whole;
}

// FIX (A), here and below: a part that the script didn't make is left out, as in menu_looks.h.
void size(CDisplayObject* part, const Vector2& size) {
    if (part) part->set_size(size);
}

void enable(bool on, const AeionBar::Strip& strip) { msr::game::enable(on, strip[0], strip[1], strip[2]); }

void paint(const AeionBar::Strip& strip, const Color& color) {
    for (const auto& part : strip) msr::game::paint(part.get(), color);
}

Color color_of(const PartRef<CSprite>& part) { return part.get() ? part.get()->m_own.m_color : Color{}; }

}  // namespace

// The yellow strip grows from the left; what is measured from its right end goes along.
void CIngameMenu::draw_aeion(float has, float most, const Color& color, bool at_once) {
    const float shown = in_steps(has);
    const Vector2 right{0x1.4cccccp-4f + shown * kLongest, kTop};
    const bool any = shown > 0;
    enable(any, m_aeion_bar.m_now);
    if (any) {
        size(m_aeion_bar.m_now[1].get(), {shown * kLongest, kHeight});
        place(m_aeion_bar.m_now[2].get(), right);
    }
    paint(m_aeion_bar.m_now, color);
    if (at_once) {
        m_aeion_blinks = 0;
        m_aeion_before = has;
    }
    draw_aeion_before(has, shown, right);
    size(m_aeion_bar.m_line.get(), {most * kLongest, kTop});
    const float longer = (most - 0.5f) * 2.0f * 0.21875f;
    size(m_aeion_bar.m_frame.get(), {0.109375f + longer, 0.0375f});
    if (CSprite* const end = m_aeion_bar.m_frame_end.get()) place(end, {0.14375f + longer + 0.109375f, end->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y});
    draw_aeion_cost(right);
}

// What was there until just now, in red behind the yellow.
void CIngameMenu::draw_aeion_before(float has, float shown, const Vector2& right) {
    const AeionBar::Strip& strip = m_aeion_bar.m_before;
    if (!crt::gt_or_nan(m_aeion_before, has)) {
        m_aeion_before = has;
        return enable(false, strip);
    }
    if (strip[1].get() && !strip[1].get()->m_own.m_enabled) m_aeion_blinks = 0;
    enable(true, strip);
    const float length = (in_steps(m_aeion_before) - shown) * kLongest;
    place(strip[0].get(), {right.x - kEnd, right.y});
    size(strip[1].get(), {length, kHeight});
    place(strip[1].get(), right);
    place(strip[2].get(), {right.x + length, right.y});
}

// What the Scan Pulse would take, at the end of what she has. Not seen until an ability is chosen, as nothing else gives it an alpha.
void CIngameMenu::draw_aeion_cost(const Vector2& right) {
    const AeionBar::Strip& strip = m_aeion_bar.m_cost;
    const float cost = std::floor(0.5f + CTunableAbilityScanningPulse::s_tunable.energy_on_activation * 0x1.04a79p-4f) * kStep * kLongest;   // 140 / 2200
    place(strip[0].get(), {right.x - cost - kEnd, kTop});
    place(strip[1].get(), {right.x - cost, kTop});
    size(strip[1].get(), {cost, kHeight});
    place(strip[2].get(), right);
    const float t = ease(back_and_forth(m_aeion_blinks * 0x1.aaaaa8p+1f));
    paint(strip, {interpolate(kCostLight.r, kCostDark.r, t), interpolate(kCostLight.g, kCostDark.g, t), interpolate(kCostLight.b, kCostDark.b, t), m_aeion_cost_alpha});
}

void CIngameMenu::show_abilities(bool on) { enable(on, m_abilities, m_aeion_parts); }

// The bar only while it still shows in red what she lost. FIX (A): without those parts the original reads through null.
void CIngameMenu::shake_abilities() {
    const String curve("SqooooooszI");
    if (CDisplayObject* const bar = m_aeion_parts.get(); bar && m_aeion_before > 0) bar->shake(curve, 0.01f, 0.5f);
    if (CDisplayObject* const cross = m_abilities.get()) cross->shake(curve, 0.01f, 0.5f);
}

// Less is shown at once, unless the bar grows just then; what is lost goes in red. More is counted up to.
void CIngameMenu::set_aeion(float has, float most) {
    HudNumber& its = m_aeion;
    size(its.m_flare.get(), {most * 0.53125f, 0.125f});
    const bool more = crt::gt_or_nan(has, its.m_shown);
    if (!more && (its.m_phase == HudNumber::kGoes || its.m_phase == HudNumber::kStill)) {
        draw_aeion(has, most, its.m_phase == HudNumber::kGoes ? color_of(m_aeion_bar.m_now[1]) : kYellow, false);
        its.m_most = most;
        its.m_shown = its.m_wanted = has;
        return;
    }
    if (its.m_phase == HudNumber::kStill || its.m_phase == HudNumber::kFull) {
        if (its.m_phase == HudNumber::kFull) msr::game::paint(its.m_flare.get(), kNoFlare);
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds;
    } else if (its.m_phase == HudNumber::kGoes) {
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds - its.m_seconds;
    }
    its.m_wanted = has;
    its.m_most = most;
}

void CIngameMenu::step_aeion(float seconds) {
    HudNumber& its = m_aeion;
    if (!g_menus->m_pauses_game && !g_menus->m_pauses_game_too) m_aeion_blinks += seconds;
    const float before = m_aeion_before;
    m_aeion_before = before - seconds * 0x1.b6cdf2p-3f;                // 30 of 140 in a second
    bool changes = crt::ge_or_nan(m_aeion_before, its.m_shown);
    if (!changes) {
        changes = m_aeion_before < before;
        m_aeion_before = its.m_shown;
    }
    const auto draw = [&](const Color& color) { draw_aeion(its.m_shown, its.m_most, color, false); };
    if (its.m_phase == HudNumber::kFull) {
        its.m_seconds -= seconds * 6.0f;
        const bool over = its.m_seconds < 0;
        msr::game::paint(its.m_flare.get(), over ? kNoFlare : Color{kFullFlare.r, kFullFlare.g, kFullFlare.b, its.m_seconds});
        if (over) its.m_phase = HudNumber::kStill;
        if (changes) draw(color_of(m_aeion_bar.m_now[1]));
        return;
    }
    if (its.m_phase == HudNumber::kStill) {
        if (changes) draw(color_of(m_aeion_bar.m_now[1]));
        return;
    }
    its.m_seconds -= seconds;
    if (its.m_seconds < 0 && its.m_phase == HudNumber::kGoes) {
        draw(kYellow);
        its.m_phase = HudNumber::kStill;
        return;
    }
    if (its.m_seconds >= 0) return draw(its.m_phase == HudNumber::kComes ? mix(kBright, kYellow, its.m_seconds * kFlareShare) : mix(kYellow, kBright, its.m_seconds * kFlareShare));
    const float light = back_and_forth(its.m_seconds * -5.0f);
    const Color color = mix(kPale, kBright, light);
    its.m_shown += its.m_speed * (seconds * 30.0f);
    if (crt::gt_or_nan(its.m_wanted, its.m_shown)) {
        m_aeion_rises.play_at(kRises, 0.75f + its.m_shown / its.m_most * 0.5f);
    } else {
        m_aeion_rises.fade();
        its.m_shown = its.m_wanted;
        if (!crt::gt_or_nan(its.m_most, std::floor(0.5f + its.m_wanted * kSteps) * kStep)) {
            msr::game::paint(its.m_flare.get(), kFullFlare);
            its.m_phase = HudNumber::kFull;
            its.m_seconds = 1.5f;
            return draw(kYellow);
        }
        its.m_phase = HudNumber::kGoes;
        its.m_seconds = interpolate(0, kFlareSeconds, 0x1.55553ep-2f + light * 0x1.55553ep-1f);
    }
    if (changes) draw(color);
}

// 2 of 140 in a 30th of a second: only this sets how fast it grows.
void CIngameMenu::settle_aeion() {
    HudNumber& its = m_aeion;
    its.m_phase = HudNumber::kStill;
    its.m_seconds = kFlareSeconds;
    its.m_shown = its.m_wanted;
    its.m_speed = 0x1.d40eep-7f;
    set_alpha(its.m_flare.get(), 0);
    draw_aeion(its.m_shown, its.m_most, kYellow, true);
}

// FIX (A): without a player the original reads through null.
void CIngameMenu::show_aeion_at_once() {
    const CSpecialEnergyComponent* const its = aeion_of_player();
    if (!its) return;
    m_aeion.m_wanted = its->m_amount * 0x1.dca01ep-12f;                // 1 / 2200
    m_aeion.m_most = its->m_most * 0x1.dca01ep-12f;
    settle_aeion();
}

void CIngameMenu::bring_aeion_back() {
    msr::game::paint(m_abilities.get(), kNoFlare);
    msr::game::paint(m_aeion_parts.get(), kNoFlare);
    m_aeion_comes_back = true;
    m_aeion_clear = 1;
}

void CIngameMenu::step_aeion_back(float seconds) {
    if (!m_aeion_comes_back) return;
    m_aeion_clear -= seconds;
    const bool over = m_aeion_clear < 0;
    const Color color{1, 1, 1, over ? 1.0f : 1.0f - m_aeion_clear};
    msr::game::paint(m_abilities.get(), color);
    msr::game::paint(m_aeion_parts.get(), color);
    if (over) m_aeion_comes_back = false, m_aeion_clear = -1;
}

// Her Reserve Tank of Aeion helps again too.
void CIngameMenu::grow_aeion_as_ever() {
    m_aeion.m_speed = 0x1.d40eep-7f;
    player_info().m_aeion_tank_is_locked = false;
}
void CIngameMenu::grow_aeion(float faster) { m_aeion.m_speed = crt::canonical(faster * 0x1.d40eep-7f); }

// As she gets the Scan Pulse: all of it, half as fast. Where the Morph Ball was the map shows a place for Aeion from then on.
void CIngameMenu::fill_aeion() {
    m_aeion.m_speed = 0x1.d40eep-8f;
    if (CSpecialEnergyComponent* const its = aeion_of_player()) its->set_amount(its->m_most);   // FIX (A): without a player the original reads through null
    if (g_game) g_game->m_board.set(StringId("s000_surface").hash(), StringId("AeionAdquired"), true);
    if (!g_minimap || !g_minimap->m_shown) return;
    if (MinimapCell* const ball = g_minimap->m_shown->cell(68, 13)) g_minimap->m_shown->update_items(*ball);
}

}  // namespace msr::game
