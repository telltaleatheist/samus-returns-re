// Samus's Reserve Tanks in the HUD: how they flash, and how one that is used fills up what it is for while the game waits. docs/menus.md, "The Reserve Tanks"
#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/panels_lock.h"
#include "game/menus/tank_signs.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/inventory_component.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"

namespace msr::game {

namespace {

constexpr struct {
    const char *m_full, *m_empty;
} kPictures[kReserveTanks] = {{"ReseveTank_E_full", "ReseveTank_E_Empty"},    // of 0x0079521C, 0x00795208
                              {"ReseveTank_S_full", "ReseveTank_S_Empty"},    // of 0x00795244, 0x00795230
                              {"ReseveTank_M_full", "ReseveTank_M_Empty"}};   // of 0x0079526C, 0x00795258
constexpr float kUsedFor = 2, kFilledFor = 2.25f, kLastFlash = 0.25f;        // seconds
constexpr Color kFullFlare{4, 3, 1, 2};                                       // at 0x00794CD4
constexpr float kDarkest = 0.8f, kSoundFades = 0.2f;
constexpr const char* kEmptySound = "gui/hud_tank_empty.wav";
constexpr const char* kLifeSound = "gui/hud_tank_lifefill.wav";
constexpr const char* kAmmoSound = "gui/hud_tank_ammofill.wav";

void show_picture(const PartRef<CSprite>& tank, size_t which, bool full) {
    if (CSprite* const sprite = tank.get()) sprite->set_picture(String(full ? kPictures[which].m_full : kPictures[which].m_empty));
}

float pitch_of(const HudNumber& its) { return 0.75f + its.m_shown / its.m_most * 0.5f; }

CIngameMenu* menu_of_play() { return g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr; }

CInventoryComponent* items_to_change() { return const_cast<CInventoryComponent*>(items_of_player()); }

}  // namespace

void CIngameMenu::find_tanks(const CDisplayObjectContainer* status) {
    static constexpr const char* kTanks[] = {"ReserveTankE", "ReserveTankS", "ReserveTankM"};
    static constexpr const char* kFlares[] = {"FlareReserveTankE", "FlareReserveTankA", "FlareReserveTankM"};
    for (size_t i = 0; i < kReserveTanks; ++i) {
        keep_part(m_hud_tanks[i], status, kTanks[i]);
        keep_part(m_tank_signs[i].m_flare, status, kFlares[i]);
        enable(true, m_tank_signs[i].m_flare);
    }
}

void CIngameMenu::read_tanks() {
    for (size_t i = 0; i < kReserveTanks; ++i) {
        m_tank_signs[i].m_is_there = has_tank(ReserveTank(i));
        m_tank_signs[i].m_is_full = m_tank_signs[i].m_is_there && tank_is_full(ReserveTank(i));
    }
}

void CIngameMenu::show_tanks(const std::array<PartRef<CSprite>, kReserveTanks>& tanks) {
    read_tanks();
    for (size_t i = 0; i < kReserveTanks; ++i) {
        show_picture(tanks[i], i, m_tank_signs[i].m_is_full);
        enable(m_tank_signs[i].m_is_there, tanks[i]);
    }
}

void CIngameMenu::show_tank_filled(ReserveTank tank) {
    TankSign& sign = m_tank_signs[size_t(tank)];
    if (sign.m_is_full) return;
    sign.m_is_full = sign.m_flashes = true;
    sign.m_seconds = kFilledFor;
}

void CIngameMenu::show_tank_used(ReserveTank tank) {
    TankSign& sign = m_tank_signs[size_t(tank)];
    if (!sign.m_is_full) return;
    sign.m_is_full = false;
    sign.m_flashes = true;
    sign.m_seconds = kUsedFor;
    m_fill_step = kFillBegins;
}

bool CIngameMenu::a_tank_flashes() const {
    return std::any_of(m_tank_signs.begin(), m_tank_signs.end(), [](const TankSign& sign) { return sign.m_is_there && sign.m_flashes; });
}

void CIngameMenu::end_tank_flashes() {
    for (TankSign& sign : m_tank_signs) {
        sign.m_flashes = false;
        set_alpha(sign.m_flare.get(), 0);
    }
}

// White while it fills and yellow at the end, when its picture changes; red when it was used, and less and less.
void CIngameMenu::flash_tanks(float seconds) {
    for (size_t i = 0; i < kReserveTanks; ++i) {
        TankSign& sign = m_tank_signs[i];
        if (!sign.m_is_there || !sign.m_flashes) continue;
        CSprite* const flare = sign.m_flare.get();
        const float before = sign.m_seconds;
        if (!sign.m_is_full && before == kUsedFor) show_picture(m_hud_tanks[i], i, false);
        const float left = sign.m_seconds = crt::canonical(before - seconds);
        if (left < 0) {
            sign.m_flashes = false;
            set_alpha(flare, 0);
        } else if (!sign.m_is_full) {
            paint(flare, {4, 0.25f, 0.25f, left * interpolate(0.5f, 1.5f, back_and_forth(left * 5.0f)) * 0.5f});
        } else if (std::bit_cast<int32_t>(left) >= std::bit_cast<int32_t>(kLastFlash)) {
            paint(flare, {1, 1, 1, interpolate(0.5f, 1.5f, back_and_forth(left * 5.0f))});
        } else {
            paint(flare, {kFullFlare.r, kFullFlare.g, kFullFlare.b, left * 8.0f});
            if (std::bit_cast<int32_t>(before) >= std::bit_cast<int32_t>(kLastFlash)) show_picture(m_hud_tanks[i], i, true);
        }
    }
}

// As play begins or goes on: one that was filled while she has none left of what it is for.
void CIngameMenu::use_missile_tank() {
    CInventoryComponent* const items = items_to_change();
    if (!tank_helps(ReserveTank::kMissiles) || !items) return;   // FIX (A): the original reads through null without the second
    for (size_t kind = 0; kind < 2; ++kind) {
        const StringId has(kAmmo[kind].m_has);
        if (items->amount(has) > 0) continue;
        const float most = items->amount(StringId(kAmmo[kind].m_most));
        if (kind == 1 && std::bit_cast<int32_t>(most) <= std::bit_cast<int32_t>(1.0f)) return;   // the original's quirk: it asks for more than one
        const float in_tank = kind == 1 ? CTunableReserveTanks::s_tunable.super_missiles : amount_in_tank(ReserveTank::kMissiles);
        const float given = in_tank > most ? most : in_tank;
        show_tank_used(ReserveTank::kMissiles);
        m_fills_missiles = kind == 0;
        empty_tank(ReserveTank::kMissiles);
        items->set(has, given);
        return set_ammo(kind, given, most);
    }
}

void CIngameMenu::use_aeion_tank() {
    CSpecialEnergyComponent* const its = aeion_of_player();
    if (!tank_helps(ReserveTank::kAeion) || !its || its->amount() > 0) return;   // FIX (A): the same
    const float most = its->m_most, in_tank = amount_in_tank(ReserveTank::kAeion), given = in_tank > most ? most : in_tank;
    show_tank_used(ReserveTank::kAeion);
    empty_tank(ReserveTank::kAeion);
    its->set_amount(given);
    constexpr float kShare = 0x1.dca01ep-12f, kSteps = 140, kStep = 0x1.d41d42p-8f;   // 1 / 2200, 1 / 140
    set_aeion(given * kShare * kSteps * kStep, std::floor(0.5f + most * kShare * kSteps) * kStep);
}

// The game waits meanwhile, and the upper screen is dark but for the HUD's upper panel. @ 0x00498F50
void CIngameMenu::fill_from_tank(float seconds) {
    if (m_fill_step == kNothingFills || (g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded)) return;
    HudNumber &missiles = m_ammo[0], &supers = m_ammo[1];
    CSprite* const cover = m_top_fade.get();
    const auto step_numbers = [&] {
        step_energy(seconds);
        step_aeion(seconds);
        step_ammo(0, seconds);
        step_ammo(1, seconds);
        return m_energy.m_phase == HudNumber::kStill && m_aeion.m_phase == HudNumber::kStill && missiles.m_phase == HudNumber::kStill && supers.m_phase == HudNumber::kStill;
    };
    const auto lights_are = [this](float light) { return m_panel_light[kMapPanel] == light && m_panel_light[kLowerPanel] == light && m_panel_light[kSidePanel] == light; };
    const auto flashes = [this](ReserveTank tank) { return m_tank_signs[size_t(tank)].m_is_there && m_tank_signs[size_t(tank)].m_flashes; };
    switch (m_fill_step) {
        case kFillBegins: {
            stop_cancel_hum();
            g_menus->m_pauses_game_too = true;
            if (m_is_in_play) g_game->fade_sound_for_menu(true);
            lock_panels({.upper = true});
            enable(true, m_top_fade);
            paint(cover, {0, 0, 0, 0});
            m_fill_step = kEmpties;
            m_fill_to = {m_energy.m_wanted, m_aeion.m_wanted, missiles.m_wanted, supers.m_wanted};
            if (flashes(ReserveTank::kEnergy)) set_energy(0, m_energy.m_most);
            if (flashes(ReserveTank::kAeion)) set_aeion(0, m_aeion.m_most);
            if (!flashes(ReserveTank::kMissiles)) return;
            const size_t kind = m_fills_missiles ? 0 : 1;
            set_ammo(kind, 0, m_ammo[kind].m_most);
            return enable(false, m_ammo[kind].m_flare);
        }
        case kEmpties: {
            float dark = (cover ? cover->m_own.m_color.a : kDarkest) + seconds * 2.0f;
            if (std::bit_cast<int32_t>(dark) > std::bit_cast<int32_t>(kDarkest)) dark = kDarkest;
            paint(cover, {0, 0, 0, dark});
            if (!step_numbers() || dark != kDarkest || !m_is_locked || !lights_are(0.5f)) return;
            play_menu_sound(kEmptySound);
            m_fill_step = kTankFlashes;
            return;
        }
        case kTankFlashes:
            flash_tanks(seconds);
            if (a_tank_flashes()) return;
            m_aeion.m_speed = 0x1.d40eep-8f;
            enable(true, missiles.m_flare, supers.m_flare);
            if (m_fill_to[0] != m_energy.m_wanted) m_life_fills.play_at(kLifeSound, pitch_of(m_energy), kSoundFades);
            if (m_fill_to[2] != missiles.m_wanted) m_ammo_fills.play_at(kAmmoSound, pitch_of(missiles), kSoundFades);
            else if (m_fill_to[3] != supers.m_wanted) m_ammo_fills.play_at(kAmmoSound, pitch_of(supers), kSoundFades);
            set_energy(m_fill_to[0], m_energy.m_most);
            set_aeion(m_fill_to[1], m_aeion.m_most);
            set_ammo(0, m_fill_to[2], missiles.m_most);
            set_ammo(1, m_fill_to[3], supers.m_most);
            m_fill_step = kFills;
            return;
        case kFills: {
            const bool done = step_numbers();
            m_life_fills.set_pitch(pitch_of(m_energy));
            m_ammo_fills.set_pitch(pitch_of(m_fills_missiles ? missiles : supers));
            if (!done) return;
            m_life_fills.fade(kSoundFades);
            m_ammo_fills.fade(kSoundFades);
            m_aeion.m_speed = 0x1.d40eep-7f;
            unlock_panels(true);
            m_fill_step = kGetsLight;
            return;
        }
        case kGetsLight: {
            const float dark = std::max((cover ? cover->m_own.m_color.a : 0) - seconds * 2.0f, 0.0f);
            paint(cover, {0, 0, 0, dark});
            if (dark != 0 || m_is_locked || !lights_are(1)) return;
            enable(false, m_top_fade);
            m_fill_step = kFillEnds;
            return;
        }
        default:
            g_menus->m_pauses_game_too = false;
            if (m_is_in_play) {
                g_game->fade_sound_for_menu(false);
            } else {
                m_is_in_play = true;
                g_game->ask_for_mode(String("INGAME"));
            }
            m_fill_step = kNothingFills;
    }
}

void CIngameMenu::begin_to_fill() {
    if (m_state == kPlay && !m_is_changing && m_fill_step == kFillBegins) fill_from_tank(0x1.111112p-5f);   // a 30th of a second, at 0x0049AE00
}

// FIX (A), here and below: without the menu the original reads through null.
void read_tanks() {
    if (CIngameMenu* const menu = menu_of_play()) menu->read_tanks();
}

void show_tank_filled(ReserveTank tank) {
    if (CIngameMenu* const menu = menu_of_play()) menu->show_tank_filled(tank);
}

void show_tank_used(ReserveTank tank) {
    if (CIngameMenu* const menu = menu_of_play()) menu->show_tank_used(tank);
}

void show_missile_tank_used(bool super_missiles) {
    CIngameMenu* const menu = menu_of_play();
    if (!menu) return;
    menu->show_tank_used(ReserveTank::kMissiles);
    menu->m_fills_missiles = !super_missiles;
}

void begin_to_fill() {
    if (CIngameMenu* const menu = menu_of_play()) menu->begin_to_fill();
}

}  // namespace msr::game
