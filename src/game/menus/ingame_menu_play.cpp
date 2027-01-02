// The pause menu's state 2: play, with the HUD on both screens. And the energy that the HUD shows. docs/menus.md, "The HUD".
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/widget_call.h"
#include "game/world/cutscene.h"
#include "game/world/dna_taking.h"
#include "game/world/entity_lists.h"
#include "game/world/husks.h"

namespace msr::game {

namespace {

constexpr float kFlareSeconds = 0.15f, kFlareShare = 0x1.aaaaa8p+2f;   // 1 / 0.15
constexpr float kNear = 0x1.4f8b58p-17f;                               // 1e-5
constexpr const char* kFullTank = "IconLife_Full_02";                  // of 0x00795190
constexpr const char* kEmptyTank = "IconLife_Empty_02";                // of 0x007951A4
constexpr const char* kAlarm = "actors/samus/lifealarm_000.wav";       // of 0x007555AC
constexpr const char* kSecondAlarm = "actors/samus/lifealarm_01.wav";  // of 0x007555B0

int32_t tanks_for(float most) { return (crt::to_s32(std::floor(most + 0.5f)) - 99) / 100; }
int32_t whole_energy(float energy) { return crt::to_s32(std::ceil(energy - kNear)); }

void set_alpha_of(const PartRef<CDisplayObject>& part, float alpha) { set_alpha(part.get(), alpha); }

// A cutscene plays or is made ready, as the drawer knows. @ 0x0013FA98
bool in_cutscene() { return g_drawer && g_drawer->m_in_cutscene; }

}  // namespace

void CIngameMenu::play_with_hud() {
    if (m_state != kResting) return;
    go_to_state(kPlay, true, false, true);
    m_play_follows = false;
}

void CIngameMenu::let_play_follow(bool follows) {
    if (m_state == kResting) m_play_follows = follows;
}

void CIngameMenu::go_on_to_play() {
    if (in_cutscene() || !m_play_follows) return;
    if (m_state == kResting) go_to_state(kPlay, true, false, true);
    m_play_follows = false;
}

// From states 1 and 26: the numbers stand still at what they were to count to. Left out: the map and its hints, the numbers that aren't here.
void CIngameMenu::enter_hud() {
    m_minimap.m_pulse_is_hidden = false;              // of 0x005089BC
    m_radar.look(false);
    settle_lock();
    if (m_state_before == kResting || m_state_before == kRide) {
        settle_hud();
        show_weapons(true);
    } else {
        show_hud_again();
    }
    end_tank_flashes();
    show_tanks(m_hud_tanks);
    show_seal_dna();
    use_missile_tank();
    use_aeion_tank();
    g_menus->set_focus(this, false);
}

void CIngameMenu::settle_hud() {
    end_tank_flashes();
    HudNumber& energy = m_energy;
    energy.m_phase = HudNumber::kStill;
    energy.m_seconds = kFlareSeconds;
    energy.m_shown = energy.m_wanted;
    energy.m_speed = 0;
    set_alpha(energy.m_flare.get(), 0);
    write_energy(energy.m_wanted, true);
    settle_aeion();
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) settle_ammo(kind);
    settle_counters();
}

void CIngameMenu::show_hud_again() {
    enable_all(true, m_of_play);
    show_map_alone();
    enable(false, m_highlight_top, m_highlight_bottom, m_top_fade);
    enable(true, m_circle);
    set_alpha(m_circle.get(), 0);
    show_weapons(true);
}

// Left out: what becomes of the touch that a widget has hold of (0x00449CF8).
void CIngameMenu::leave_hud() {
    if (m_next_state == kNewAbilityPage || m_next_state == kNewItemPage) m_message.close();
    if (m_next_state != kPause) m_minimap.leave_wave();
    g_menus->set_focus(this, false);
}

void CIngameMenu::step_message(float seconds) {
    if (m_message.step(seconds)) {
        if (m_message.fills_aeion()) fill_aeion();
        do_kept_input();
    }
    if (m_message.begins_last()) grow_aeion_as_ever();
    m_message.step_buttons(seconds);
}

void CIngameMenu::say_enough_dna(const StringId& seal) {
    lock_panels({.map = true});
    m_minimap.show_seal(seal);
    m_enough_step = 4;
    m_enough_seconds = 7;
    m_enough_is_husk = false;
}

void CIngameMenu::say_husk(const StringId& husk) {
    lock_panels({.map = true});
    m_minimap.show_husk(husk);
    m_enough_step = 4;
    m_enough_seconds = 7;
    m_enough_is_husk = true;
    Minimap::know(StringId("husk"), true);
}

void CIngameMenu::step_enough_dna(float seconds) {
    if (m_enough_step < 1) return;
    m_enough_seconds -= seconds;
    constexpr float kUntil[] = {0, 2, 4.5f, 5};      // the map is back, it goes back, the square flashes, the map is there
    if (!(m_enough_seconds < kUntil[m_enough_step - 1]) || --m_enough_step > 2) return;
    if (m_enough_step == 2 && (m_enough_is_husk ? m_minimap.flash_husk() : m_minimap.flash_seal())) play_menu_sound("gui/hud_eggfound.wav");   // @ 0x0018C940
    if (m_enough_step == 1) m_minimap.go_back_to_her(1);
    if (m_enough_step > 0) return;
    if (m_enough_is_husk) {
        husk_was_shown();
        g_game->keep(String("DNAUsed"), String(""), {});
        return;
    }
    CEntity* const samus = game_entities().m_player.get();
    if (auto* const takes = samus ? dna_taking_of(*samus) : nullptr) takes->let_go();
}

// While a Reserve Tank fills her up nothing else is done, and it waits for the end of another lock. Left out: the map.
void CIngameMenu::step_hud(float seconds) {
    if (in_cutscene() && g_cutscenes.plays() && g_cutscenes.take().m_can_be_skipped && !m_is_changing) {   // through one that can't be skipped the HUD stays
        rest();
        m_play_follows = true;
        return;
    }
    step_lock(seconds);
    step_weapon_groups(seconds);
    step_enough_dna(seconds);
    step_message(seconds);
    m_message.step_dna_comes(seconds);
    step_aeion_back(seconds);
    if (m_is_changing) return step_weapons(seconds);
    if (m_fill_step != kNothingFills) {
        if (m_fill_step != kFillBegins || !m_is_locked) fill_from_tank(seconds);
        return;
    }
    m_tutorial.step(seconds);
    if (g_cutscenes.plays()) m_radar.look(false);
    m_radar.step(seconds, m_message.m_is_open);
    step_weapons(seconds);
    flash_tanks(seconds);
    step_energy(seconds);
    step_aeion(seconds);
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) step_ammo(kind, seconds);
    step_counters(seconds);
}

// The panels come from beyond their edges, and go there.
void CIngameMenu::change_hud(float seconds) {
    if (m_change_seconds == 0 && !m_goes_by_a) stop_alarm();
    const float shown = step_change(seconds);
    step_hud(seconds);
    if (!(m_is_leaving && m_next_state == kRide)) set_alpha(m_windows.get(), shown);   // the question of an elevator stays
    move_panels(shown);
    if (!is_change_over()) return;
    if (!m_is_leaving) {
        choose_alarm(whole_energy(m_energy.m_shown));
        if (a_tank_flashes()) m_kept_input = kKeptNone;
    } else if (!m_goes_by_a) {
        m_tutorial.forget(true);
        m_tutorial.m_waiting = TutorialMessage::kNone;
    }
    end_change();
}

// The upper screen gets dark meanwhile, or light again. With a tank that is about to fill her up the game waits on, until it has.
void CIngameMenu::change_hud_and_pause(float seconds) {
    const bool fills = m_fill_step == kFillBegins;
    if (!fills && m_change_seconds == 0 && m_goes_by_a) stop_alarm();
    const float shown = step_change(seconds);
    step_hud(seconds);
    move_panels(shown);
    enable(true, m_top_fade);
    set_alpha(m_top_fade.get(), std::min(1.0f - shown, 0.8f));
    if (!is_change_over()) return;
    if (!m_is_leaving) {
        if (!fills) {
            m_is_in_play = true;
            g_game->ask_for_mode(String("INGAME"));   // 0x0027379C
        }
        enable(false, m_top_fade);
        if (!fills) choose_alarm(whole_energy(m_energy.m_shown));
        if ((m_state_before == kNewAbilityPage || m_state_before == kNewItemPage) && std::exchange(m_message.m_sounds_after, false)) play_menu_sound("generic/obtencion.wav");   // of 0x007555A8
        if (a_tank_flashes()) m_kept_input = kKeptNone;
    }
    end_change();
}

void CIngameMenu::move_panels(float shown) {
    const auto& [upper, lower, side] = m_of_play;
    place(lower.get(), {0, interpolate(1, 0.875f, shown)});
    set_alpha_of(lower, shown * m_panel_light[kLowerPanel]);
    place(upper.get(), {0, interpolate(-0.125f, 0, shown)});
    set_alpha_of(upper, shown * m_panel_light[kUpperPanel]);
    place(side.get(), {interpolate(0.875f, 0.78125f, shown), 0});
    set_alpha_of(side, shown * m_panel_light[kSidePanel]);
}

// Left out, in all of the lock: the button for the menu, which goes out (+0x29C, 0x00492D74, 0x00485F18). Ours doesn't show it.
void CIngameMenu::lock_panels(const LitPanels& stay_lit) {
    m_is_locked = true;
    m_stay_lit = stay_lit;
    choose_alarm(whole_energy(m_energy.m_shown));
}

void CIngameMenu::unlock_panels(bool while_it_fills) {
    if (!while_it_fills && m_fill_step != kNothingFills && m_fill_step != kFillBegins) return;
    m_is_locked = false;
    m_stay_lit = kAllLit;
    choose_alarm(whole_energy(m_energy.m_shown));
}

void CIngameMenu::unlock_for_abilities() {
    if (!m_abilities_dont_unlock) unlock_panels();
}

// The pages of the pause menu end a lock, as does the page of a new thing. One that comes before play does stays.
void CIngameMenu::settle_lock() {
    const bool from_page = m_state_before == kPause || m_state_before == kAbilitiesPage || m_state_before == kStatusPage || m_state_before == kNewAbilityPage || m_state_before == kNewItemPage;
    if (m_is_locked && from_page) m_is_locked = m_abilities_dont_unlock = false, m_stay_lit = kAllLit;
    for (size_t i = 0; i < m_panel_light.size(); ++i) m_panel_light[i] = !m_is_locked || m_stay_lit[i] ? 1 : 0.5f;
}

void CIngameMenu::step_lock(float seconds) {
    const std::array<CDisplayObject*, 3> panels{m_of_play[0].get(), m_of_play[1].get(), m_of_play[2].get()};
    for (size_t i = 0; i < m_panel_light.size(); ++i) {
        float& light = m_panel_light[i];
        const bool rises = !m_is_locked || m_stay_lit[i];
        if (rises ? !(light < 0.999f) : !(light > 0.501f)) continue;
        light = rises ? std::min(crt::canonical(light + seconds * 2), 1.0f) : std::max(crt::canonical(light - seconds * 2), 0.5f);
        if (!m_is_changing && i < panels.size()) set_alpha(panels[i], light);
    }
}

// The flare is as wide as the tanks and the number.
void CIngameMenu::set_energy(float energy, float most) {
    if (CSprite* const flare = m_energy.m_flare.get()) flare->set_size({0.1875f + float(tanks_for(most)) * 0x1.e66666p-6f, 0.125f});
    HudNumber& its = m_energy;
    if (its.m_shown == energy) {
        its.m_most = most;
        write_energy(energy, false);
        its.m_shown = its.m_wanted = energy;
        return;
    }
    if (its.m_phase == HudNumber::kStill || its.m_phase == HudNumber::kFull) {
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds;
    } else if (its.m_phase == HudNumber::kGoes) {
        its.m_phase = HudNumber::kComes;
        its.m_seconds = kFlareSeconds - its.m_seconds;
    }
    its.m_wanted = energy;
    const bool falls = energy <= its.m_shown;
    const float way = falls ? its.m_shown - energy : energy - its.m_shown;
    its.m_speed = way >= (falls ? 75.0f : 150.0f) ? interpolate(2.5f, falls ? 0x1.251112p+5f : 0x1.251112p+4f, way * 0x1.dd0f24p-11f) : 2.5f;
    its.m_most = most;
    its.m_rises = its.m_shown < its.m_wanted;
}

void CIngameMenu::step_energy(float seconds) {
    HudNumber& its = m_energy;
    CSprite* const flare = its.m_flare.get();
    if (its.m_phase == HudNumber::kStill) return;
    if (its.m_phase == HudNumber::kFull) {
        its.m_seconds -= seconds * 6.0f;
        if (its.m_seconds < 0) its.m_phase = HudNumber::kStill;
        return paint(flare, its.m_seconds < 0 ? Color{1, 1, 1, 0} : Color{4, 3, 0.5f, its.m_seconds});
    }
    its.m_seconds -= seconds;
    const auto shine = [&](float alpha) { paint(flare, its.m_rises ? Color{1, 1, 1, alpha} : Color{4, 0.25f, 0.25f, alpha}); };
    if (its.m_seconds < 0 && its.m_phase == HudNumber::kGoes) {
        its.m_phase = HudNumber::kStill;
        return set_alpha(flare, 0);
    }
    if (its.m_seconds >= 0) return shine(its.m_phase == HudNumber::kComes ? interpolate(1.5f, 0, its.m_seconds * kFlareShare) : interpolate(0, 1.5f, its.m_seconds * kFlareShare));
    const float light = interpolate(0.5f, 1.5f, back_and_forth(its.m_seconds * -5.0f));
    const float way = its.m_speed * (seconds * 30.0f);
    its.m_shown = its.m_rises ? its.m_shown + way : its.m_shown - way;
    shine(light);
    if (its.m_rises ? !(its.m_shown < its.m_wanted) : !(its.m_wanted < its.m_shown)) {
        its.m_shown = its.m_wanted;
        if (its.m_wanted < its.m_most) {
            its.m_phase = HudNumber::kGoes;
            its.m_seconds = interpolate(0, kFlareSeconds, light * 0x1.55553ep-1f);
        } else {
            paint(flare, {4, 3, 0.5f, 2});
            its.m_phase = HudNumber::kFull;
            its.m_seconds = 1.5f;
        }
    }
    write_energy(its.m_shown, false);
}

// The last two digits, and a tank for each hundred.
void CIngameMenu::write_energy(float energy, bool without_alarm) {
    const int32_t all = whole_energy(energy), full = all / 100, tanks = tanks_for(m_energy.m_most);
    char digits[16];
    std::snprintf(digits, sizeof digits, "%02d", int(all % 100));
    if (CText* const text = m_energy.m_text.get()) text->set_text(String(digits));
    for (int32_t i = 0; i < int32_t(m_energy_tanks.size()); ++i) {
        CSprite* const tank = m_energy_tanks[size_t(i)].get();
        enable(i < tanks, m_energy_tanks[size_t(i)]);
        if (tank && i < tanks) tank->set_picture(String(i < full ? kFullTank : kEmptyTank));
    }
    if (!without_alarm) choose_alarm(all);
}

// One sound below 50, two below 25.
void CIngameMenu::choose_alarm(int32_t energy) {
    if (m_is_locked || m_state != kPlay || energy < 1 || energy >= 50) return stop_alarm();
    m_alarm.play(kAlarm, energy < 25 ? 0.3f : 0.2f);
    if (energy < 25) m_second_alarm.play(kSecondAlarm, 0.15f);
    else m_second_alarm.stop();
}

void CIngameMenu::stop_alarm() {
    m_alarm.stop();
    m_second_alarm.stop();
}

}  // namespace msr::game
