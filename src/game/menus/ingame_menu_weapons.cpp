// The buttons at the side of the lower screen for what her gun fires. docs/menus.md, "The HUD".
#include <algorithm>
#include <string>

#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/world/energy_wave.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/samus_movement.h"

namespace msr::game {

namespace {

constexpr float kDim = 0.4f, kPowerBombsMost = 0.2f;
constexpr size_t kThird = 2;

bool has_power_bombs(const CEntity& player) {
    const auto* const items = dynamic_cast<const CInventoryComponent*>(player.way(Way::kInventory));
    return items && items->amount(StringId("ITEM_WEAPON_POWER_BOMB_MAX")) > 0;   // FIX (A): the original reads through null without them
}

bool samus_plays(const CEntity& player) { return dynamic_cast<const CSamusMovement*>(player.way(Way::kPlayerMovement)); }

void paint_group(const WeaponGroup& group) { paint(group.m_all.get(), {1, 1, 1, group.m_alpha}); }

bool same_but_alpha(const Color& a, const Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

}  // namespace

BigMenuButtons CIngameMenu::weapons() {
    return {std::span(m_weapons).first(3), m_chosen, m_state_seconds, m_accepted, {nullptr, nullptr, m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kNarrowButtonLines};
}

void CIngameMenu::find_weapons() {
    const auto* const side = part_of<CDisplayObjectContainer>(m_composition.get(), "SideComposition");
    static constexpr const char* kGroups[] = {"SamusWeapons", "MorphWeapons"};
    for (size_t i = 0; i < m_weapon_groups.size(); ++i) keep_part(m_weapon_groups[i].m_all, side, kGroups[i]);
    for (size_t i = 0; i < m_weapons.size(); ++i) {
        const CDisplayObjectContainer* const in = m_weapon_groups[i == kThird ? 1 : 0].m_all.get();
        const std::string name = "Weapon" + std::to_string(i + 1), look = i == 3 ? "Boost" : "Big";
        m_weapons[i] = {.m_base = part_of<CSprite>(in, name + "Base"), .m_badge = part_of<CSprite>(in, name + "Icon"), .m_colors = kSmallButtonColors,
                        .m_selected_picture = i == 3 ? "ButtonHexagonBoost_Selected" : "ButtonHexagonBig_Selected",
                        .m_normal_picture = i == 3 ? "ButtonHexagonBoost_Normal" : "ButtonHexagonBig_Normal"};
        if ((i == 0 || i == 3) && m_weapons[i].m_base) m_weapons[i].m_base->set_focusable(true);
    }
}

// The three show her beams, or, while they are readied, what else she can fire; and then, before she has a third of those, that she has Power Bombs, which only the ball lays.
// During the Beam Burst the fourth is there in place of the first two, with a picture of its own and no look at what she has.
// FIX (A): a group without a gun is one she hasn't; the original reads through null.
void CIngameMenu::show_weapons(bool at_once) {
    const CEntity *const player = game_entities().m_player.get(), *const samus = game_entities().m_first_player.get();
    if (!player || !samus || !game_entities().m_second_player.get()) return;
    const auto* const guns = dynamic_cast<const CGunComponent*>(samus->way(Way::kGun));
    if (!guns) return;
    const bool readied = guns->uses_second(), as_samus = samus_plays(*player), bombs = has_power_bombs(*player);
    m_weapon_groups[0].m_dims = !as_samus;
    m_weapon_groups[1].m_dims = readied ? as_samus == bombs : !as_samus;
    if (at_once) {
        for (WeaponGroup& each : m_weapon_groups) {
            each.m_alpha = each.m_dims ? kDim : 1.0f;
            paint_group(each);
        }
    }
    const bool was_there = m_weapons[3].m_base && m_weapons[3].m_base->m_own.m_enabled, bursts = !readied && beam_burst_is_on();
    for (size_t i = 0; i < m_weapons.size(); ++i) enable_small(i == kThird || (i == 3) == bursts, m_weapons[i]);
    BigMenuButtons buttons = weapons();
    const CGun* const fires = guns->in_use();
    bool shows_bombs = false;
    for (size_t i = 0; i < 3; ++i) {
        if (bursts && i == 1) continue;
        BigMenuButton& button = m_weapons[bursts && i == 0 ? 3 : i];
        const CGun* gun = nullptr;
        if (readied) gun = i < guns->m_seconds.size() ? guns->m_seconds[i].get() : nullptr;
        else gun = i < guns->m_groups.size() && !guns->m_groups[i].empty() ? guns->m_groups[i][0].get() : nullptr;
        const auto be_there = [&button](bool there) {
            if (button.m_base) button.m_base->set_focusable(there);
            if (button.m_badge) button.m_badge->set_enabled(there);
        };
        if (&button == &m_weapons[3]) {
            if (fires && gun && fires->m_name == gun->m_name) {
                if (at_once || m_chosen != &button || m_shown_gun != fires) buttons.choose(button, at_once, true);
            } else if (at_once || !was_there) {
                buttons.turn_off(button);
            }
        } else if (readied && i == kThird && guns->m_seconds.size() <= kThird && bombs) {
            shows_bombs = true;
            if (button.m_badge) button.m_badge->set_picture(String("Icon_PowerBomb"));
            be_there(true);
            button.m_fading = 0;
            if (button.m_base) button.m_base->set_picture(String(button.m_selected_picture));
            paint(button.m_base, {button.m_colors[3].r, button.m_colors[3].g, button.m_colors[3].b, 0});
            paint(button.m_badge, mix(button.m_colors[6], button.m_colors[7], (m_weapon_groups[1].m_alpha - kDim) * 0x1.aaaaap+0f));
        } else if (!gun || !gun->is_owned()) {
            button.m_fading = 0;
            if (button.m_base) button.m_base->set_picture(String(button.m_normal_picture));
            paint(button.m_base, button.m_colors[0]);
            be_there(false);
        } else {
            if (button.m_badge) button.m_badge->set_picture(String((std::string("Icon_") + gun->m_name.c_str()).c_str()));
            be_there(true);
            if (fires && fires->m_name == gun->m_name) {
                if (at_once || m_chosen != &button || m_shown_gun != fires) buttons.choose(button, at_once, true);
            } else if (at_once || (m_shows_power_bombs && !readied && i == kThird) || (button.m_base && same_but_alpha(button.m_base->m_own.m_color, button.m_colors[0]))) {
                buttons.turn_off(button);
            }
        }
    }
    if (!readied || shows_bombs) m_shows_power_bombs = shows_bombs;
    m_shown_gun = fires;
}

void CIngameMenu::step_weapon_groups(float seconds) {
    for (WeaponGroup& each : m_weapon_groups) {
        if (each.m_dims ? !(each.m_alpha > 0.401f) : !(each.m_alpha < 0.999f)) continue;
        each.m_alpha = each.m_dims ? std::max(each.m_alpha - seconds * 3.0f, kDim) : std::min(each.m_alpha + seconds * 3.0f, 1.0f);
        if (!m_is_changing) paint_group(each);
    }
    if (m_weapon_groups[1].m_dims) {
        m_power_bombs_light -= seconds * 0.25f;
        if (m_power_bombs_light < 0) m_power_bombs_light = 0, m_power_bombs_rise = true;
    } else if (m_weapon_groups[1].m_alpha >= 1 && m_shows_power_bombs) {
        m_power_bombs_light += seconds * (m_power_bombs_rise ? 0.5f : -0.5f);
        if (m_power_bombs_light < 0) m_power_bombs_light = 0, m_power_bombs_rise = true;
        else if (m_power_bombs_rise && m_power_bombs_light > kPowerBombsMost) m_power_bombs_light = kPowerBombsMost, m_power_bombs_rise = false;
    } else {
        m_power_bombs_rise = true;
    }
    if (!m_shows_power_bombs) return;
    const BigMenuButton& third = m_weapons[kThird];
    const float share = ease((m_weapon_groups[1].m_alpha - kDim) * 0.5f + m_power_bombs_light * 0x1.aaaaa8p+1f);
    paint(third.m_badge, mix(third.m_colors[6], third.m_colors[7], share));
}

// While the ball plays the chosen one stands still.
void CIngameMenu::step_weapons(float seconds) {
    const CEntity* const player = game_entities().m_player.get();
    const bool stands = player && !samus_plays(*player);
    BigMenuButtons buttons = weapons();
    for (BigMenuButton& each : m_weapons) buttons.step_weapon(each, seconds, stands);
}

}  // namespace msr::game
