// The game itself, without a window, in Area 1: Samus uses the Scan Pulse and the game is paused while its wave goes over the map. Under the pause menu no square is lit any more, and as play goes on the wave is
// sent out again with the clock that it had; then it comes to its end, and the squares about her are known. The page of a new item, and that of a new ability, end a wave for good:
// what it hadn't come to isn't known. The test gives her the abilities and her Aeion, and puts her into a room.
#include "used_in_play.h"

#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/world/ability_component.h"
#include "game/world/inventory_component.h"
#include "game/world/special_energy_component.h"
#include "upgrades/map_view.h"

namespace {

constexpr const char* kLevel = "s010_area1";
constexpr Vector3 kRoom{-300, 2900, 0};

CAbilityComponent& abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
bool is_ready() { return abilities().ability(StringId("ScanningPulse"))->state() == CAbility::kReady; }
MinimapScenario& map() { return *g_minimap->m_shown; }
size_t lit() { return size_t(std::ranges::count_if(map().m_cells, [](const MinimapCell& each) { return each.m_state >= 4; })); }
size_t known() { return size_t(std::ranges::count_if(map().m_cells, [](const MinimapCell& each) { return each.m_square && each.m_state != 0 && each.m_state < 4; })); }
void say() { std::printf("  state %d, wave %d, clock %.2f, %zu in the list, %zu lit, %zu known\n", menu().m_state, g_minimap->m_wave_is_on, double(map().m_wave_clock), map().m_lit.size(), lit(), known()); }

void presses(const char* button, bool down) {
    const auto which = std::ranges::find(kControls, std::string_view(button), [](const ControlDefault& each) { return std::string_view(each.name); }) - std::begin(kControls);
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[size_t(which)][0]), down);
    SDL_UpdateJoysticks();
}
// The map alone, as it lies over a view of that size.
void save_map(const std::string& name) {
    if (!pictures) return;
    constexpr int kWide = 1280, kHigh = 720;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kWide, kHigh);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        g_map_view->draw(renderer, {0, 0, kWide, kHigh}, kHigh);
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

size_t known_before = 0;
bool was_lit = false;

// The button for the ability, until its wave is on its way.
bool sends_pulse(uint32_t since) {
    if (!since) known_before = known();
    if (since == 5) presses("a", true);
    if (since == 9) presses("a", false);
    if (!g_minimap->m_wave_is_on || map().m_wave_clock > 0.7f || !lit()) return false;
    say();
    return true;
}

void nothing_is_lit(const char* under) {
    say();
    check(!g_minimap->m_wave_is_on && map().m_lit.empty() && lit() == 0 && g_minimap->pulse_alpha() == 0, std::string("under ") + under + " no square is lit, the pale one isn't there, and the wave is over");
}

// As an item does that she takes, up to where its window goes.
void takes(const char* item, const char* native) {
    dynamic_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId(item), 1);
    static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->m_new_item = StringId(item);
    check(script::call(native), std::string(native) + " is called");
}

// A turns the page's text, and B goes once all of it was read.
bool reads(uint32_t since, int32_t page) {
    const bool there = menu().m_state == page && !menu().m_is_changing, read = there && !menu().m_back.m_is_on;
    presses("a", there && !read && since % 8 < 4);
    presses("b", read && since % 8 < 4);
    return menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing;
}

// For two seconds after it.
bool stays_dark(uint32_t since) {
    if (!since) presses("a", false), presses("b", false), was_lit = false;
    was_lit |= lit() > 0;
    if (since < 60) return false;
    say();
    check(!was_lit && known() == known_before, "no square lights up after it, and none more is known");
    return true;
}

// She can use it again, and the map is as if she knew nothing of it.
bool is_ready_again(uint32_t since) {
    if (since < 60 || g_minimap->m_wave_is_on || lit() || !is_ready() || menu().m_state != CIngameMenu::kPlay) return false;
    for (MinimapCell& each : map().m_cells) each.m_state = 0;
    return true;
}

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_CheckPoint_005"), StringId("samus"), 0, String(""), String(""));
        if (since < 200 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str()) return false;
        abilities().unlock_ability("ScanningPulse", true), abilities().choose_any();
        put(kRoom);
        return true;
    }},
    {"the room", 300, [](uint32_t since) { return since > 60 && is_ready() && menu().m_state == CIngameMenu::kPlay; }},
    {"the pulse", 200, [](uint32_t since) {
        if (!since) known_before = known();
        if (since == 5) presses("a", true);
        if (since == 9) presses("a", false);
        if (!g_minimap->m_wave_is_on || map().m_wave_clock > 0.7f) return false;
        say();
        check(lit() > 40, "the wave has gone out over the map");
        save_map("1_pulse");
        presses("start", true);
        return true;
    }},
    {"paused", 200, [](uint32_t since) {
        if (since == 4) presses("start", false);
        if (menu().m_state != CIngameMenu::kPause || menu().m_is_changing || since < 90) return false;
        say();
        check(g_minimap->m_wave_is_on, "the wave isn't at its end");
        check(map().m_lit.empty() && lit() == 0, "under the pause menu no square is lit");
        check(known() == known_before, "and none is known for it");
        check(g_minimap->pulse_alpha() == 0, "nor is the pale square there");
        save_map("2_paused");
        presses("start", true);
        return true;
    }},
    {"play goes on", 200, [](uint32_t since) {
        if (since == 4) presses("start", false);
        if (menu().m_state != CIngameMenu::kPlay || !lit()) return false;
        say();
        check(g_minimap->m_wave_is_on && map().m_wave_clock <= 0.7f && map().m_wave_clock > 0.2f, "the wave has the clock that it had");
        check(map().m_lit.size() == 81, "and goes out again over all of its squares");
        return true;
    }},
    {"its end", 300, [](uint32_t since) {
        if (since == 8) save_map("3_goes_on");
        if (g_minimap->m_wave_is_on || lit()) return false;
        say();
        check(known() > known_before, "the squares about her are known");
        save_map("4_end");
        return true;
    }},
    {"ready again", 900, is_ready_again},
    {"a second pulse", 200, [](uint32_t since) {
        if (!sends_pulse(since)) return false;
        save_map("5_pulse");
        takes("ITEM_WEAPON_WAVE_BEAM", "Game.GoToStateItemStatus");
        return true;
    }},
    {"a new item", 200, [](uint32_t since) {
        if (menu().m_state != CIngameMenu::kNewItemPage || menu().m_is_changing || since < 90) return false;
        nothing_is_lit("the page of a new item");
        save_map("6_new_item");
        return true;
    }},
    {"it is read", 600, [](uint32_t since) {
        return reads(since, CIngameMenu::kNewItemPage);
    }},
    {"no wave goes on", 100, [](uint32_t since) {
        if (!stays_dark(since)) return false;
        save_map("7_after_it");
        return true;
    }},
    {"ready once more", 900, is_ready_again},
    {"a third pulse", 200, [](uint32_t since) {
        if (!sends_pulse(since)) return false;
        takes("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", "Game.GoToStateItemSpecialAbilities");
        return true;
    }},
    {"a new ability", 200, [](uint32_t since) {
        if (menu().m_state != CIngameMenu::kNewAbilityPage || menu().m_is_changing || since < 30) return false;
        nothing_is_lit("the page of a new ability");
        return true;
    }},
    {"it is read too", 600, [](uint32_t since) {
        return reads(since, CIngameMenu::kNewAbilityPage);
    }},
    {"nor this one", 100, stays_dark},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false), aeion_of(who())->set_amount(aeion_of(who())->m_most); }

}  // namespace

int main() { return play("pulse_and_pause", 6000, 15); }
