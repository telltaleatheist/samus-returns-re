// The game itself, without a window, with the Baby Metroid while Samus uses something: a save station, a recharge, a Teleport Station and an elevator, which takes it along. Then what it does behind the ship while she fights Ridley, whom the test
// leaves out.
// The argument is what the random numbers begin with, and moves where Samus stands.
#include "with_the_baby.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "game/collision/boxes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/action_tags.h"
#include "game/world/cutscene.h"
#include "game/world/ridley_room.h"
#include "game/world/teleporter_component.h"
#include "upgrades/map_view.h"

namespace {

constexpr float kShip = -8450;                       // where it stands

float shift() { return 20 * float((first_number - 1) % 4); }
const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
void press_a(bool down) {
    static bool before = false;
    if (std::exchange(before, down) == down) return;
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = SDL_SCANCODE_L, event.key.down = down;
    keyboard->handle_event(event);
}
bool asks() { return menu().m_message.m_is_open && !menu().m_message.m_is_moving && !menu().m_is_changing; }

// She goes onto it, lets it do what it does, says yes when asked, and is free again; the Baby is beside her hand meanwhile.
struct Use {
    bool uses = false, rides = false;                // she did, and an elevator took her along
    uint32_t gaps = 0;                               // that she seemed to have let go of it, between two of her actions there
    uint32_t steps = 0, beside = 0;                  // that she used it, and of them those with the Baby at its place, playing what it plays then
    float farthest = 0, rose = 0;                    // from her on the way up
} use;
bool uses(uint32_t since, float x, float y, const char* what) {
    static const StringId kRides("useelevator");
    static float from = 0;
    static bool did = false;
    if (since == 0) {
        use = {}, from = y, did = false;
        stands_at(her(), x + 160 - shift(), y);
        baby()->put_at({here().x - 100, here().y + 60, 220});
        return false;
    }
    press(!use.uses && std::fabs(here().x - x) > 40 ? std::vector{here().x < x ? kRight : kLeft} : kNone);
    press_a(asks() && since % 16 < 4);
    if (since % 10 == 0) save(std::string(what) + "_" + std::to_string(1000 + since));
    use.gaps += use.uses && ai().m_she_uses && !did && is_in(kLevel), did = ai().m_she_uses;
    if (ai().m_she_uses) use.uses = true, ++use.steps, use.beside += plays(*baby()) == "relaxinteract" && from_goal() < 30 && from_her() < 200;
    if (action_goes_on(her(), kRides) && is_in(kLevel)) use.rides = true, use.farthest = std::max(use.farthest, from_her()), use.rose = std::max(use.rose, at().y - from);
    return use.uses && !ai().m_she_uses && !is_ignored() && is_at_her_side();
}
bool was_beside(const char* what) {
    std::printf("  used for %u steps, with the Baby beside her hand in %u, %u gaps\n", use.steps, use.beside, use.gaps);
    tells(what);
    check(use.steps > 100 && use.beside * 10 > use.steps * 7, std::string(what) + ": the Baby waits beside her hand");
    check(use.gaps == 0, std::string(what) + ": and never looks away between two of her actions, as in the original");
    return true;
}

const Part kParts[] = {
    {"its scene", 2500, [](uint32_t since) {
        press(since < 200 && !g_cutscenes.plays() ? std::vector{kLeft} : kNone);
        return since >= 200 && !g_cutscenes.plays() && is_there();
    }},
    {"a save station", 700, [](uint32_t since) { return uses(since, -2900, 13050, "station") && was_beside("station"); }},
    {"a recharge", 700, [](uint32_t since) {
        static const StringId kMissilesNow("ITEM_WEAPON_MISSILE_CURRENT");
        auto* const has = dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory));
        if (since == 0) has->set(kMissilesNow, 3);
        if (!uses(since, -2100, 21550, "recharge")) return false;
        check(has->amount(kMissilesNow) > 3, "she has missiles again");
        return was_beside("recharge");
    }},
    {"a Teleport Station", 1500, [](uint32_t since) {
        constexpr const char *kFrom = "LE_Teleporter_10_01", *kTo = "LE_Teleporter_10_02";
        static std::vector<std::string> played;
        static float farthest = 0;
        static uint32_t there = 0;
        CEntity* const its = game_entities().find(StringId(kFrom), 0xFF);
        if (since == 0) {
            played.clear(), farthest = 0, there = 0;
            for (const char* const each : {kFrom, kTo}) g_game->m_board.set(teleport_locations().hash(), StringId(each), String(kLevel));   // as if she had found both
            dynamic_cast<CUsableComponent*>(its->part(StringId("USABLE")))->player_is_reset(g_game->m_board);
            stands_at(her(), its->place.place().x + 340 - shift(), its->place.place().y + 200);
            baby()->put_at({here().x - 100, here().y + 60, 220});
            return false;
        }
        const bool rode = here().y < 0;
        if (rode && !there && is_there()) there = since;
        press(!there && since < 200 && its && std::fabs(here().x - its->place.place().x) > 30 ? std::vector{here().x < its->place.place().x ? kRight : kLeft} : kNone);
        press_a((asks() || g_map_view->choice().is_open()) && since % 16 < 4);
        if (since % 10 == 0) save("teleporter_" + std::to_string(1000 + since));
        if (!is_there()) return false;
        if (const std::string now = plays(*baby()); played.empty() || played.back() != now) played.push_back(now), std::printf("  %u", since), tells(rode ? "comes" : "goes");
        if (ai().m_she_uses) farthest = std::max(farthest, from_her());
        if (!there || since < there + 60 || ai().m_she_uses || is_ignored() || !is_at_her_side()) return false;
        const auto did = [](const char* what) { return std::ranges::find(played, what) != played.end(); };
        std::printf("  %.0f from her at most\n", double(farthest));
        check(did("teleportinit") && did("teleportend"), "the Baby plays something as she goes, and something else as she comes");
        return true;
    }},
    {"an elevator", 900, [](uint32_t since) {
        if (!uses(since, 6500, 26850, "elevator") || !is_in(kNext)) return false;
        std::printf("  it rose by %.0f beside her, %.0f from her at most\n", double(use.rose), double(use.farthest));
        check(use.rides && use.rose > 600 && use.farthest < 300, "it goes up with her");
        check(is_there() && has_it() == 1, "and is beside her where it ends");
        return was_beside("elevator");
    }},
    {"behind the ship", 900, [](uint32_t since) {
        static std::vector<std::string> played;
        static float before = 0, most = 0, left = 0;
        if (since == 0) {
            played.clear(), before = most = 0;
            stands_at(her(), kShip - 1650 - shift(), 2027);
            animation_of(*baby())->play(StringId("ridleystage2"), -1.0f, 2);   // as the fight's script does
        }
        press(since > 200 && since < 320 ? std::vector{kRight} : kNone);
        if (since % 20 == 0) save("ship_" + std::to_string(1000 + since));
        if (const std::string now = plays(*baby()); now.starts_with("ridleystage2special") && (played.empty() || played.back() != now)) played.push_back(now);
        if (since > 60) most = std::max(most, std::fabs(at().x - before));
        before = at().x;
        if (since == 190) {
            left = at().x;
            tells("ship");
            check(baby()->place.place().z < -800 && left < kShip - 700, "it is behind the ship, on the side where she is");
        }
        if (since < 700) return false;
        tells("ship");
        check(baby()->place.place().z < -800 && at().x > kShip + 700, "and flies to the other end after her");
        check(most > 5 && most < 60, "without a jump: " + std::to_string(most) + " in a step at most");
        std::printf(" ");
        for (const std::string& each : played) std::printf(" %s", each.c_str());
        std::printf("\n");
        check(played.size() > 3, "and plays there");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const int kChecks = 15;
void begins_with(Blackboard& board) { board.set(String("PLAYER_INVENTORY").hash(), StringId("ITEM_BABY_HATCHLING"), 1.0f); }

}  // namespace

// Ridley's AI, which knows his room, isn't ported: one around the ship, so that its middle is where the ship is.
std::optional<Bounds2> msr::game::ridleys_room() { return Bounds2{{kShip - 2400, 1000}, {kShip + 2400, 4000}}; }
