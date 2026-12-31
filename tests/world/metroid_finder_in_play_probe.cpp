// The game itself, without a window, with the bags of the Metroid finder, by a gamepad. In Area 3 Samus uses one near a Gamma Metroid that flees from cave to cave: that one is marked on the map in the corner, on the whole one and in the pause menu, and the page says so.
// While it is marked no other can be, and a save keeps the mark. As the Metroid flees the mark goes. In the next fight a second bag marks it where it is now, and the mark goes as it dies. With all of them dead the page says that none is left.
#include "gamma_flees.h"
#include "gift_menu_by_pad.h"

#include "game/minimap/minimap_drawing.h"
#include "game/world/cutscene.h"
#include "upgrades/gift_button.h"
#include "upgrades/map_view.h"

namespace {

size_t drawn_behind = 0;

std::string marked() {
    String its("");
    g_game->m_board.get(StringId("GAME").hash(), StringId("CurrentMetroidID"), &its);
    return its.c_str();
}
std::string its_name() { return "SG_" + std::string(fight->arena) + letter(); }
bool flashes_at(const std::string& name) { return g_minimap->m_mark_flashes_for >= 0 && g_minimap->m_marked && g_minimap->m_marked->m_entity == name.c_str(); }
// In red, in the middle of the Metroid's picture, on any of our three maps.
bool is_drawn() {
    int rings = 0;
    for (const MapPicture& each : map_pictures(*g_minimap, 0)) rings += each.m_is_light && each.m_color.r == 1 && each.m_color.g == 0.5f;
    return rings == 1;
}
std::string number() {
    const CLabel* const label = g_gift_button->number();
    return label && label->m_own.m_enabled ? [](const std::u16string& its) { return std::string(its.begin(), its.end()); }(label->laid_out()) : "";   // as it is drawn
}
std::vector<const MinimapSign*> metroids() {
    std::vector<const MinimapSign*> all;
    for (const MinimapSquare& square : g_minimap->m_shown->m_data.m_squares)
        for (const MinimapSign& sign : square.m_signs)
            if (sign.m_is & MinimapSign::kMetroid) all.push_back(&sign);
    return all;
}

const Part kParts[] = {
    {"it comes", 900, [](uint32_t since) {
        if (since == 0) {
            for (const char* const each : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB", "ITEM_VARIA_SUIT"}) has(each, 1);
            g_gift_bags->set(GiftSetting::kPlay), g_game->m_time_played = 20 * 1800;   // ten hours: enough bags have come
            her().put_at(thing(fight->near)->place.place());
        }
        if (since < 120) return false;
        if (since == 120) puts_bags({{Gift::kEnergy, 1}, {Gift::kMetroidFinder, 3}});
        return begins(since - 120, 1, false);
    }},
    {"a bag", 300, [](uint32_t since) {
        is_well();
        if (!presses(since, {"start", "right", "a", "down"})) return false;
        std::printf("  she is at %d %d, and %zu Metroids are on the files of this map\n", g_minimap->her_column(), g_minimap->her_row(), metroids().size());
        check(is_listed({Gift::kEnergy, Gift::kMetroidFinder}, 1, "use") && number() == "4" && marked().empty() && !is_drawn(), "in the fight the finder can be used");
        save_both("before");
        return true;
    }},
    {"it is marked", 300, [](uint32_t since) {
        static int frames = 0;
        if (since > 0 && drawn) ++frames, drawn_behind = drawn;
        if (!presses(since, {"a"})) return false;
        std::printf("  marked: %s, and it is %s\n", marked().c_str(), its_name().c_str());
        check(marked() == its_name() && flashes_at(marked()) && is_drawn(), "it marks the one that she fights, in the cave where that is now");
        check(is_listed({Gift::kEnergy, Gift::kMetroidFinder}, 1, "is_marked") && page().did() == "marked", "the page says so, and that a second one can't be");
        check(number() == "3" && (frames == 1 || pictures), "the menu is drawn once more behind the page, and the number on its button is right at once");
        save_both("marked");
        return true;
    }},
    {"not twice", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(are_held({{Gift::kEnergy, 1}, {Gift::kMetroidFinder, 2}}) && page().did().empty() && page().says() == "is_marked", "another press uses none, and the page says why");
        save_both("marked_already");
        return true;
    }},
    {"the pause menu's map", 300, [](uint32_t since) {
        static float before = 0;
        if (since == 0) before = g_minimap->m_mark_flashes_for;
        if (!presses(since, {"b"})) return false;
        std::printf("  %zu draws behind the page, %zu without it\n", drawn_behind, drawn);
        check(drawn_behind == drawn, "behind the page the number was drawn, too");
        check(!page().is_open() && g_map_view->shows_in_pause() && g_minimap->m_mark_flashes_for > before && is_drawn(), "it flashes on the pause menu's map");
        save_both("pause");
        return true;
    }},
    {"the small map", 300, [](uint32_t since) {
        is_well();
        if (!presses(since, {"b"}) || !plays_on() || !g_map_view->shows_small()) return false;
        check(flashes_at(its_name()), "and on the one in the corner");
        save_both("small");
        return true;
    }},
    {"the whole map", 300, [](uint32_t since) {
        static float before = 0;
        static const MinimapSquare *far = nullptr, *its = nullptr;
        if (since == 0) before = g_minimap->m_mark_flashes_for;
        if (since == 0) press("map", true);
        if (since == 4) press("map", false);
        if (since == 34) {
            check(g_map_view->is_open() && g_minimap->m_mark_flashes_for > before + 0.8f && is_drawn(), "on the whole one it goes on, though the game stands still");
            save_both("whole");
            // One where she never was: the map shows as far as there, and the cursor goes there.
            for (const MinimapSquare& each : g_minimap->m_shown->m_data.m_squares)
                for (const MinimapSign& sign : each.m_signs)
                    if (sign.m_is & MinimapSign::kMetroid && (!far || each.m_column < far->m_column)) far = &each;
            std::printf("  the first is in column %d\n", far->m_column);
            its = std::exchange(g_minimap->m_marked_in, far);
            press("left", true);
        }
        if (since == 34 + 120) {
            press("left", false);
            std::printf("  the cursor is in column %d\n", g_map_view->cursor().column());
            check(far->m_column < its->m_column && g_map_view->cursor().column() == far->m_column, "the map shows as far as to the marked one, wherever that is");
            g_minimap->m_marked_in = its;
            press("map", true);
        }
        if (since == 34 + 124) press("map", false);
        return since > 170 && !g_map_view->is_open();
    }},
    {"a save", 900, [](uint32_t since) {
        static std::string then;
        is_well();
        if (since == 0) then = marked(), check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}) && g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the game is saved, and goes on from its files");
        if (since < 200) return false;
        check(marked() == then && flashes_at(then), "that Metroid is still marked, and flashes from the start");
        return true;
    }},
    {"it is found", 900, [](uint32_t since) { return begins(since, 1, false); }},
    {"it flees", 1500, [](uint32_t since) {
        static std::string then;
        static uint32_t fled_at = 0;
        if (since == 0) then = marked(), check(then == its_name(), "it is there");
        if (!fled_at && !flees(since, 0.55f, fight->most * 0.6f)) {
            if (marked() != then && fled() == 0) check(false, "the mark is gone before it flees");
            return false;
        }
        if (!fled_at) fled_at = since, check(marked().empty(), "as it is in another cave nothing is marked any longer"), std::printf("  the ring is at %.2f\n", double(g_minimap->m_mark_flashes_for));
        if (since < fled_at + 25) return false;
        check(g_minimap->m_mark_flashes_for < 0 && !is_drawn() && g_gift_bags->can_use(Gift::kMetroidFinder) == GiftBags::Use::kYes, "the ring has faded, and another bag can be used");
        return true;
    }},
    {"it is found again", 900, [](uint32_t since) { return begins(since, 0.6f, true); }},
    {"another bag", 300, [](uint32_t since) {
        is_well();
        if (!presses(since, {"start", "right", "a", "down", "a"})) return false;
        check(marked() == its_name() && flashes_at(marked()) && are_held({{Gift::kEnergy, 1}, {Gift::kMetroidFinder, 1}}), "it is marked where it is now");
        return true;
    }},
    {"it dies", 1500, [](uint32_t since) {
        static uint32_t gone = 0;
        is_well();
        if (since == 0) press("b", true);
        if (since == 4) press("b", false);
        if (since == 20) press("b", true);
        if (since == 24) press("b", false);
        if (since < 60 || !plays_on()) return false;
        const Gamma it = now_there();
        if (!gone && marked().empty()) gone = since, check(!it || it.life->is_dead(), "the mark goes as it is dead");
        if (it && !it.life->is_dead() && since % 30 == 0) hurt(it, 0);
        if (!gone || since < gone + 25) return false;
        check(flag("_AllDead") && g_minimap->m_mark_flashes_for < 0 && !is_drawn(), "it is dead, and nothing flashes");
        return true;
    }},
    {"free again", 2500, [](uint32_t) { return is_well(), plays_on() && !is_ignored() && !g_cutscenes.plays() && dynamic_cast<const IngameMode&>(*g_game->m_mode).can_open_menu(); }},
    {"none is left", 300, [](uint32_t since) {
        if (since == 0)
            for (const MinimapSign* const each : metroids()) {
                const std::string name = each->m_entity.c_str(), arena = "Arena_" + name.substr(3, name.rfind('_') - 3);
                g_game->m_board.set(each->m_level.hash(), StringId(("entity_" + name + "_enabled").c_str()), false);
                g_game->m_board.set(each->m_level.hash(), StringId((arena + "_AllDead").c_str()), true);
            }
        if (!presses(since, {"start", "right", "a", "down", "a"})) return false;
        check(is_listed({Gift::kEnergy, Gift::kMetroidFinder}, 1, "none_left") && marked().empty() && are_held({{Gift::kEnergy, 1}, {Gift::kMetroidFinder, 1}}), "with all of them dead the page says that none is left, and keeps the bag");
        save_both("none_left");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(10000, 35);
}
