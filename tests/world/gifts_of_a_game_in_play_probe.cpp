// The game itself, without a window, with Ridley on the surface: the fourteen hours that all bags of the order take, one half hour after the other, and each kind used once by a gamepad on the page. Before that how the bags are had is changed on the
// page in the pause menu's options in the middle of the game, to all open, to none and back, and nothing is lost. At last a tank and Fusion Mode are used with all open, and the game is finished so. The time played is set, not waited for.
#include "gifts_by_pad.h"

#include "game/world/special_energy_component.h"
#include "upgrades/gift_button.h"
#include "upgrades/loudness_page.h"

namespace {

constexpr float kBag = 1800;
constexpr const char* kLasting[] = {"FusionMode", "GalleryMetroidIIUnlocked", "GalleryConceptArtUnlocked", "GalleryMusicUnlocked"};
constexpr const char* kTanks[] = {"ITEM_RESERVE_TANK_LIFE_ACTIVE", "ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE", "ITEM_RESERVE_TANK_MISSILE_ACTIVE"};

CInventoryComponent& items() { return *static_cast<CInventoryComponent*>(her().way(Way::kInventory)); }
bool is_on(Blackboard& board, const char* section, const char* name) {
    bool on = false;
    return board.get(StringId(section).hash(), StringId(name), &on) && on;
}
int tanks() {
    int all = 0;
    for (const char* const each : kTanks) all += is_on(g_game->m_board, "GAME", each);
    return all;
}
int in_file() {
    int all = 0;
    for (const char* const each : kLasting) all += is_on(g_game->m_profile_board, "SETTINGS", each);
    return all;
}
int all_held() {
    int all = 0;
    for (const int each : g_gift_bags->book().held) all += each;
    return all;
}
// Each of its kinds can be used then.
void uses_up() {
    life_of(her())->set_life(40, true);
    aeion_of_player()->set_amount(100);
    for (const char* const each : {"ITEM_WEAPON_MISSILE_CURRENT", "ITEM_WEAPON_SUPER_MISSILE_CURRENT", "ITEM_WEAPON_POWER_BOMB_CURRENT"}) items().set(StringId(each), 1);
}

std::vector<GiftSetting> kept;                       // as the page asked for
GiftBook before;
bool same_bags() {
    const GiftBook now = read_gifts(g_game->m_board, 1000);
    return now.held == before.held && now.order == before.order && now.given == before.given && now.looked_at == before.looked_at;
}
std::vector<Gift> had;                               // as they came
std::array<int, kGifts> used{};

const std::vector<Gift> kAllOpen{Gift::kMetroidFinder, Gift::kEnergyTank, Gift::kAeionTank, Gift::kMissileTank, Gift::kFusionMode, Gift::kMetroid2Art, Gift::kConceptArt, Gift::kMusic};

const Part kParts[] = {
    {"an hour", 300, [](uint32_t since) {
        if (since == 0) {
            keeps_her_well();
            items().set(StringId("ITEM_WEAPON_SUPER_MISSILE_MAX"), 10);
            g_keep_gifts = [](GiftSetting now) { kept.push_back(now); };
            g_gift_bags->set(GiftSetting::kPlay), g_game->m_time_played = 5 * kBag;
        }
        if (since < 5) return false;
        before = g_gift_bags->book();
        check(before.given == 5 && all_held() == 5, "five bags wait");
        g_game->keep(String("before him"), String("[MANTAIN]"), {});
        return true;
    }},
    {"the page in the options", 300, [](uint32_t since) {
        if (!presses(since, {"start", "left", "a", "y", "up"})) return false;
        check(is_in(CIngameMenu::kOptions) && g_loudness_page->is_open() && g_loudness_page->chosen() == 3, "how the bags are had is the last line of the page that Y opens in the options");
        save_both("setting_play");
        return true;
    }},
    {"all open", 300, [](uint32_t since) {
        if (!presses(since, {"right", "right"})) return false;
        check(g_gift_bags->setting() == GiftSetting::kAll && kept.empty(), "to the right: all open, and no further");
        save_both("setting_all");
        return true;
    }},
    {"what is open", 300, [](uint32_t since) {
        if (!presses(since, {"b", "b"})) return false;
        check(kept == std::vector{GiftSetting::kAll} && is_in(CIngameMenu::kPause), "B closes it, and what was set is to be kept");
        return true;
    }},
    {"its list", 300, [](uint32_t since) {
        if (!presses(since, {"right", "right", "a"})) return false;
        check(!g_gift_button->is_pulsing() && !g_gift_button->number()->m_own.m_enabled, "the button is lit without a number, and rests");
        check(page().kinds() == kAllOpen && page().chosen() == 0, "the page has all that lasts and the finder, and no refill");
        check(same_bags(), "the bags that were won stay as they were");
        save_both("all_open");
        return true;
    }},
    {"none", 300, [](uint32_t since) {
        if (!presses(since, {"b", "left", "left", "a", "y", "up", "left", "left", "left"})) return false;
        check(g_gift_bags->setting() == GiftSetting::kNone, "to the left: none, and no further");
        save_both("setting_none");
        return true;
    }},
    {"play goes on", 300, [](uint32_t since) {
        if (!presses(since, {"b", "b", "b"}) || !plays_on()) return false;
        g_game->m_time_played = 7 * kBag;
        return true;
    }},
    {"nothing comes", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right"})) return false;
        check(!second_is_chosen() && same_bags(), "with none the button is passed over, nothing comes, and what was won stays");
        return true;
    }},
    {"by playing again", 300, [](uint32_t since) {
        if (!presses(since, {"left", "left", "a", "y", "up", "right", "b", "b", "b"}) || !plays_on()) return false;
        check(g_gift_bags->setting() == GiftSetting::kPlay && g_gift_bags->book().given == 7 && all_held() == 7, "won by playing again: all seven that are due by now are there");
        return true;
    }},
    // From the order's first bag on, each as it comes.
    {"fourteen hours", 1500, [](uint32_t since) {
        static std::array<int, kGifts> held{};
        const uint32_t bag = since / 4 + 1;
        if (since == 0) g_game->m_board.remove(StringId("GIFT_BAGS").hash());
        if (since % 4 == 0) {
            if (bag == 29) return check(had.size() == 28 && all_held() == 28, "28 bags came, one with each half hour"), true;
            held = g_gift_bags->book().held, g_game->m_time_played = float(bag) * kBag;
        }
        if (since % 4 == 3) {
            const auto now = g_gift_bags->book().held;
            for (size_t i = 0; i < kGifts; ++i)
                for (int each = held[i]; each < now[i]; ++each) had.push_back(Gift(i));
        }
        return false;
    }},
    {"what they were", 10, [](uint32_t) {
        bool right_place = true, all = true;
        for (size_t i = 0; i < kGifts; ++i) {
            const GiftKind& kind = gift_kind(Gift(i));
            all &= std::ranges::count(had, Gift(i)) == kind.bags;
            for (size_t at = 0; at < had.size(); ++at)
                if (had[at] == Gift(i) && kind.is_permanent()) right_place &= int(at) + 1 >= kind.first && int(at) + 1 <= kind.last;
        }
        check(all && right_place, "of each kind as many as there should be, and the lasting ones when they should come");
        return true;
    }},
    {"all of them", 300, [](uint32_t since) {
        if (since == 0) uses_up();
        if (!presses(since, {"start", "right", "a"})) return false;
        check(page().kinds().size() == kGifts && page().says() == "use", "the page lists all thirteen kinds");
        save_both("all_kinds");
        return true;
    }},
    // One of each, from below: a line goes with its last bag, and the ones above stay where they are.
    {"each kind once", 1500, [](uint32_t since) {
        static size_t line = kGifts, then = 0;
        static uint32_t began = 0;
        static GiftBook book;
        if (since == 0) began = 0, line = kGifts;
        if (since == began) {
            if (line == 0) return true;
            book = g_gift_bags->book(), then = --line;
        }
        const Gift gift = Gift(then);
        // Around from the first line to the last, and then up one by one; the list has fewer lines each time.
        static bool is_there = false;
        if (since == began) is_there = false;
        if (page().kinds().empty()) return check(false, "the page lists them"), true;
        if (!is_there) {
            if ((since - began) % 20 == 0 && page().kinds()[page().chosen()] == gift) is_there = true, began = since;
            else return presses((since - began) % 20, {"up"}), false;
        }
        const bool asks = GiftBags::is_asked_first(gift);
        const bool done = asks ? presses(since - began, {"a", "a"}) : presses(since - began, {"a"});
        if (!done) return false;
        if (!page().is_open()) return check(false, "the page stays open"), true;
        GiftBook now = g_gift_bags->book();
        used[then] = book.of(gift) - now.of(gift);
        if (used[then] != 1) std::printf("  %s: %d used, and the page says %s\n", gift_kind(gift).name, used[then], page().says().c_str());
        began = since + 1;
        return false;
    }},
    {"what came of it", 300, [](uint32_t since) {
        if (since < 5) return false;
        check(std::ranges::count(used, 1) == int(kGifts), "each could be used once");
        check(tanks() == 3 && in_file() == 4, "three Reserve Tanks are in, and Fusion Mode and the gallery's three parts are in the file");
        return true;
    }},
    {"to play", 300, [](uint32_t since) {
        if (!presses(since, {"b", "b"}) || !plays_on()) return false;
        g_game->m_time_played = 40 * kBag;
        return true;
    }},
    {"after them", 10, [](uint32_t since) {
        if (since < 5) return false;
        const GiftBook now = g_gift_bags->book();
        int lasting = 0;
        for (size_t i = 0; i < kGifts; ++i) lasting += gift_kind(Gift(i)).is_permanent() ? now.held[i] : 0;
        check(now.given == 40 && all_held() == 28 - 13 + 12 && lasting == 0, "after them only common ones come");
        // As in a file that has nothing yet, but with a bag of one of them.
        for (const char* const each : kTanks) g_game->m_board.set(StringId("GAME").hash(), StringId(each), false);
        for (const char* const each : kLasting) g_game->m_profile_board.set(StringId("SETTINGS").hash(), StringId(each), false);
        g_game->m_board.set(StringId("GAME").hash(), StringId("CurrentMetroidID"), String(""));
        puts_bags({{Gift::kEnergy, 1}, {Gift::kEnergyTank, 1}});
        g_gift_bags->set(GiftSetting::kAll);
        return true;
    }},
    {"a tank with all open", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right", "a", "down", "a", "a"})) return false;
        check(tanks() == 1 && page().kinds().size() == 7, "a Reserve Tank goes in, and its line goes");
        const GiftBook book = read_gifts(g_game->m_board, 1000);
        check(book.held[size_t(Gift::kEnergyTank)] == 0 && book.held[size_t(Gift::kEnergy)] == 1, "so does the bag of it that was won, and no other");
        return true;
    }},
    {"Fusion Mode with all open", 300, [](uint32_t since) {
        if (!presses(since, {"down", "down", "a"})) return false;
        check(in_file() == 1 && page().did() == "in_file" && page().kinds().size() == 6, "Fusion Mode is in the file, without a wait");
        save_both("fusion_all_open");
        return true;
    }},
    {"to play once more", 300, [](uint32_t since) { return presses(since, {"b", "b"}) && plays_on(); }},
    {"an ending with all open", 1500, [](uint32_t since) {
        if (since == 0) g_game->save(String("test"), String("[MANTAIN]"), true, {});
        if (since == 60) g_game->save_as_finished();
        if (since == 65) check(!saving().is_going_on() && g_game->go_on_from_save(), "the finished game is gone on with");
        if (since < 100 || !plays_on() || g_game->m_scenario_is_loading || g_game->m_request.m_asked) return false;
        static uint32_t there = 0;
        if (!there) there = since, g_gift_bags->set(GiftSetting::kPlay);
        if (since < there + 10) return false;
        std::vector<Gift> lasting;
        for (size_t i = 0; i < kGifts; ++i)
            if (gift_kind(Gift(i)).is_permanent() && g_gift_bags->book().held[i]) lasting.push_back(Gift(i));
        check(lasting == std::vector{Gift::kAeionTank, Gift::kMissileTank, Gift::kMetroid2Art, Gift::kConceptArt, Gift::kMusic}, "won by playing from then on: what lasts and is still missing is there");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(9000, 23); }
