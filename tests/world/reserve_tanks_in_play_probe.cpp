// The game itself, without a window, beside Ridley's room: Samus's three Reserve Tanks out of their gift bags. The page asks before one goes in, by a gamepad's buttons, and the HUD shows it then. At no energy she lives on once,
// in the very step of the hit, and dies the second time; Aeion comes back as the last of it is used up, and missiles after the last one. Meanwhile the game waits. A death brings back what was used since the checkpoint, and a save keeps
// a tank as empty as it was. That a new game over an old one has none is in new_game_in_play.
#include "gifts_by_pad.h"

#include "game/menus/panels_lock.h"
#include "game/menus/tank_signs.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/reserve_tanks.h"
#include "game/world/special_energy_component.h"
#include "upgrades/one_view.h"

namespace {

constexpr ReserveTank kEach[] = {ReserveTank::kEnergy, ReserveTank::kAeion, ReserveTank::kMissiles};
constexpr const char* kMissilesNow = "ITEM_WEAPON_MISSILE_CURRENT";

float missiles() { return items_of_player()->amount(StringId(kMissilesNow)); }
float aeion() { return aeion_of_player()->amount(); }
float most_energy() { return life_of(her())->most(); }

// Of energy, Aeion and missiles: 'F' full, 'E' empty, '-' she hasn't it; the game itself, and what the HUD shows.
std::string tanks() {
    std::string all;
    for (const ReserveTank each : kEach) all += !has_tank(each) ? '-' : tank_is_full(each) ? 'F' : 'E';
    return all;
}
std::string tanks_seen() {
    std::string all;
    for (const auto& each : menu().m_hud_tanks) all += !each.get()->m_own.m_enabled ? '-' : std::string(each.get()->m_picture_name.c_str()).ends_with("_full") ? 'F' : 'E';
    return all;
}
bool flashes(ReserveTank tank) { return menu().m_tank_signs[size_t(tank)].m_flashes; }

void fill(ReserveTank tank) { show_tank_filled(tank), fill_tank(tank); }   // as a station does

HitResult hurt(float damage) {
    Hit hit;
    hit.m_damage = damage;
    return life_of(her())->hit(hit);
}

// After a tank was used: the game waits until it has filled her up, and then goes on.
bool fills(uint32_t since, ReserveTank tank, const char* name) {
    static float time = 0;
    static uint32_t seen = 0;
    static Vector3 place;
    if (since == 0) return seen = 0, false;
    if (since == 3) {
        time = g_game->m_game_time, place = here();
        check(g_game->is_paused() && panels_are_locked() && menu().m_fill_step != CIngameMenu::kNothingFills, "the game waits, and the panels are locked");
        press("start", true);
    }
    if (since == 6) press("start", false);
    const uint32_t step = uint32_t(menu().m_fill_step + 1);
    if (since > 3 && menu().m_fill_step != CIngameMenu::kNothingFills) {
        seen |= 1u << step;
        if (g_game->m_game_time != time || here().x != place.x || here().y != place.y) check(false, "nothing moves meanwhile");
        static uint32_t at_step = 0, before = 0;
        at_step = step == before ? at_step + 1 : 0, before = step;
        if (menu().m_fill_step == CIngameMenu::kTankFlashes && at_step == 9) check(flashes(tank), "the tank flashes red"), save_both(std::string(name) + "_flashes");
        if (menu().m_fill_step == CIngameMenu::kFills && at_step == 12) save_both(std::string(name) + "_fills");
        return false;
    }
    if (since < 10 || g_game->is_paused()) return false;
    std::printf("  it took %u steps\n", since);
    check(seen == 0b1111100 && plays_on() && !panels_are_locked(), "after all its steps she plays on, and START wasn't heard");
    return true;
}

const Part kParts[] = {
    {"without any", 60, [](uint32_t since) {
        if (since == 40) check(tanks() == "---" && tanks_seen() == "---", "she has none, and the HUD shows none"), g_gift_bags->set(GiftSetting::kPlay), g_game->m_time_played = 3 * 1800;
        if (since < 50) return false;
        puts_bags({{Gift::kEnergyTank, 1}, {Gift::kAeionTank, 1}, {Gift::kMissileTank, 1}});
        life_of(her())->set_life(40, true);
        return true;
    }},
    {"the page", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right", "a"})) return false;
        check(is_listed({Gift::kEnergyTank, Gift::kAeionTank, Gift::kMissileTank}, 0, "use"), "the page lists the three, and they can be used");
        save_both("page");
        return true;
    }},
    {"the question", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(is_listed({Gift::kEnergyTank, Gift::kAeionTank, Gift::kMissileTank}, 0, "sure") && tanks() == "---", "A: it asks, and nothing is in yet");
        save_both("question");
        return true;
    }},
    {"no", 300, [](uint32_t since) {
        if (!presses(since, {"down", "b"})) return false;
        check(is_listed({Gift::kEnergyTank, Gift::kAeionTank, Gift::kMissileTank}, 0, "use") && tanks() == "---", "down: nothing. B: the question goes, the page stays, and the bag too");
        return true;
    }},
    {"yes", 300, [](uint32_t since) {
        if (!presses(since, {"a", "a"})) return false;
        check(is_listed({Gift::kAeionTank, Gift::kMissileTank}, 0, "use") && tanks() == "F--" && energy() == 40, "A and A: it is in, and full, and she has no more energy than before");
        return true;
    }},
    {"the others", 300, [](uint32_t since) {
        if (!presses(since, {"a", "a", "a", "a"})) return false;
        check(is_listed({}, 0, "back") && tanks() == "FFF" && are_held({}), "the others as well");
        return true;
    }},
    {"in the HUD", 400, [](uint32_t since) {
        if (since < 60 && !presses(since, {"b", "b"})) return false;
        if (since == 70) check(plays_on() && tanks_seen() == "FFF" && !flashes(ReserveTank::kEnergy) && !flashes(ReserveTank::kAeion) && !flashes(ReserveTank::kMissiles), "back in play all three are there and full, and none flashes"), save_both("come");
        if (since < 160) return false;
        check(tanks_seen() == "FFF" && !g_game->is_paused(), "and they stay so");
        save_both("full");
        g_game->keep(String("with the tanks"), String("[MANTAIN]"), {});
        return true;
    }},
    {"no energy", 600, [](uint32_t since) {
        if (since == 0) {
            const CLifeComponent& life = *life_of(her());
            check(energy() == 40, "she has 40");
            const HitResult came = hurt(100);
            std::printf("  the hit: %d, she has %.0f of %.0f\n", int(came), double(energy()), double(most_energy()));
            check(!life.is_dead() && energy() == std::min(most_energy(), CTunableReserveTanks::s_tunable.life) && tanks() == "EFF", "a hit that would take all her energy: in the same step the tank gives her what it holds, and she never died");
        }
        if (!fills(since, ReserveTank::kEnergy, "energy")) return false;
        check(tanks_seen() == "EFF" && menu().m_energy.m_shown == energy() && !life_of(her())->is_dead(), "its picture is empty, and the HUD shows her energy");
        save_both("empty");
        return true;
    }},
    {"Aeion", 600, [](uint32_t since) {
        if (since == 0) {
            aeion_of_player()->set_amount(100);
            aeion_of_player()->use(100);
            check(aeion() == std::min(aeion_of_player()->most(), CTunableReserveTanks::s_tunable.energy) && tanks() == "EEF", "as the last of it goes the tank fills it");
        }
        if (!fills(since, ReserveTank::kAeion, "aeion")) return false;
        check(tanks_seen() == "EEF", "and the HUD shows it as empty");
        return true;
    }},
    {"the last missile", 600, [](uint32_t since) {
        static uint32_t used = 0;
        auto& items = *static_cast<CInventoryComponent*>(her().way(Way::kInventory));
        if (since == 0) used = 0, items.set(StringId(kMissilesNow), 1), press("r", true);
        if (since == 20) press("y", true);
        if (since == 23) press("y", false), press("r", false);
        if (!used && tanks() == "EEE") {
            used = since, fills(0, ReserveTank::kMissiles, "");
            check(missiles() == CTunableReserveTanks::s_tunable.missiles, "R and Y: her last one goes, and the tank gives her others");
            return false;
        }
        if (!used || !fills(since - used, ReserveTank::kMissiles, "missiles")) return false;
        check(tanks_seen() == "EEE" && menu().m_ammo[0].m_shown == missiles(), "the HUD shows both");
        return true;
    }},
    {"it is saved", 300, [](uint32_t since) {
        if (since == 0) g_game->save(String("test"), String("[MANTAIN]"), true, {});
        return since > 60 && !saving().is_going_on();
    }},
    {"the second time", 1500, [](uint32_t since) {
        if (since == 0) {
            life_of(her())->set_life(40, true);
            hurt(100);
            check(life_of(her())->is_dead(), "without a full tank the same hit kills her");
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->on_activated(yes);
        }
        if (since < 200 || !plays_on() || g_game->m_scenario_is_loading || life_of(her())->is_dead()) return false;
        check(tanks() == "EEE" && tanks_seen() == "EEE", "she tries again from there, with all three empty");
        check(menu().m_fill_step == CIngameMenu::kNothingFills && !g_game->is_paused(), "and nothing waits");
        return true;
    }},
    {"the save", 1500, [](uint32_t since) {
        static bool refilled = false;
        if (since == 0) {
            for (const ReserveTank each : kEach) fill(each);
            refilled = tanks() == "FFF";
        }
        if (since == 100) check(refilled && tanks_seen() == "FFF", "they are filled again, as a station does it"), check(g_game->go_on_from_save(), "the save is read");
        if (since < 160 || !plays_on() || g_game->m_scenario_is_loading || g_game->m_request.m_asked) return false;
        check(tanks() == "EEE", "and has them empty, as they were");
        return true;
    }},
    {"the menu and back", 300, [](uint32_t since) {       // here play didn't go by the title, whose way in asks for the HUD anew
        if (!presses(since, {"start", "b"}) || !plays_on()) return false;
        check(tanks_seen() == "EEE", "which the HUD shows as play goes on out of the menu");
        return true;
    }},
    {"a death with one", 1500, [](uint32_t since) {
        static bool was_dead = false;
        if (since == 0) fill(ReserveTank::kEnergy), life_of(her())->set_life(40, true), g_game->keep(String("with one"), String("[MANTAIN]"), {});
        if (since == 100) hurt(100), check(!life_of(her())->is_dead() && tanks() == "EEE", "one more is used after a checkpoint");
        if (since == 500) life_of(her())->set_life(40, true), hurt(100), check(life_of(her())->is_dead(), "and then she dies");
        if (since > 500) was_dead = true;
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->on_activated(yes);
        }
        if (since < 700 || !was_dead || !plays_on() || g_game->m_scenario_is_loading || life_of(her())->is_dead()) return false;
        check(tanks() == "FEE" && tanks_seen() == "FEE", "she tries again, and it is full as it was at the checkpoint");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(4000, 36); }
