// The game itself, without a window: a seal that wants more DNA than Samus brings shows her where the next Metroid is. At the seal of Area 1 she gives two of four. It chooses the husk of a Metroid that she hasn't met and lights it. The map alone stays lit, goes to the husk's square, a ring flashes there, and it
// comes back to her. A checkpoint is kept, she can go on, and START opens the pause menu. The ring stays on the map, also after a save, until she meets that Metroid; the husk goes dark then, and the seal's next choice is another one.
// Its pictures: before, husk_square, husk_flash, back, by_husk, met, each with the touch screen.
#include "panels_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/minimap/minimap.h"
#include "game/minimap/minimap_drawing.h"
#include "game/world/boss_ai.h"
#include "game/world/dna_seal.h"
#include "game/world/fx_component.h"
#include "game/world/husks.h"

namespace {

constexpr const char *kPlatform = "LE_Platform_ChozoUnlockAreaDNA", *kSeal = "LE_ChozoUnlockAreaDNA";
CMetroidDNAUsableComponent* seal() {
    const CEntity* const its = one_called(kSeal);
    return its ? dynamic_cast<CMetroidDNAUsableComponent*>(its->part(StringId("USABLE"))) : nullptr;
}
CInventoryComponent& items() { return *static_cast<CInventoryComponent*>(who().way(Way::kInventory)); }
int32_t dna_of_seal() {
    int32_t dna = -1;
    g_game->m_board.get(section_of_level(), StringId("entity_LE_ChozoUnlockAreaDNA_usedDNA"), &dna);
    return dna;
}
std::string kept_text(Blackboard& from, const char* section, const char* name) {
    String its("");
    from.get(StringId(section).hash(), StringId(name), &its);
    return its.c_str();
}
// Or will, once she is near enough for its room to be in play.
bool shines(const std::string& husk, bool is_seen = false) {
    const CEntity* const its = one_called(husk.c_str());
    const auto* const effects = its ? dynamic_cast<const CFXComponent*>(its->way(Way::kFX)) : nullptr;
    if (!effects) return false;
    const auto light = std::ranges::find_if(effects->m_kept, [](const auto& each) { return each.m_name == StringId("husk"); });
    return light != effects->m_kept.end() && (light->m_effect->m_object.m_on || (!is_seen && !effects->enabled() && light->m_was_on));
}
std::string first_husk, its_group;
const MinimapCell* cell_of(const std::string& husk) { return g_minimap->m_shown->cell_with_husk(StringId(husk.c_str())); }
bool flashes_at(const std::string& husk) { return g_minimap->m_flashes_for >= 0 && !g_minimap->m_flash_is_seal && cell_of(husk) && g_minimap->m_flashing == cell_of(husk)->m_square; }
bool looks_at(const MinimapCell& cell) {
    const Vector2 to = her_mark_place(g_minimap->m_shown->m_data, cell.m_square->m_column, cell.m_square->m_row), is = g_minimap->looks_at();
    return std::hypot(to.x - is.x, to.y - is.y) < 0.001f;
}
bool walks_onto_seal() {
    const float to = one_called(kPlatform)->place.place().x;
    if (std::fabs(at().x - to) > 40) push(at().x < to ? 1 : -1, 0);
    return std::fabs(at().x - to) <= 40;
}
CBossAIComponent* metroid_here() {
    for (const CEntity* const each : game_entities().m_stepped.m_entities)
        if (each && each->on && !each->is_going)
            if (auto* const ai = dynamic_cast<CBossAIComponent*>(each->way(Way::kAI)); ai && ai->m_fights) return ai;
    return nullptr;
}

const std::vector<Part> kParts = {
    {"to Area 1", 1500, [](uint32_t since) {
        if (since == 2) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        return since > 100 && g_game->m_scenario == StringId("s010_area1") && !g_game->m_scenario_is_loading && is_free();
    }},
    {"beside the seal", 400, [](uint32_t since) {
        const Vector3 there = one_called(kPlatform)->place.place();
        if (since % 20 == 0 && since <= 60) {            // again once the ground there is in play
            const auto ground = [&there](float beside) { return ground_under(who(), {there.x + beside, there.y + 200, 0}).y; };
            float beside = 150;
            for (const float each : {400.0f, -400.0f, 300.0f, -300.0f, 220.0f, -220.0f})
                if (std::fabs(ground(each) - ground(0)) < 150) beside = each;
            put({there.x + beside, there.y + 200, 0}, beside > 0 ? -1 : 1);
        }
        if (since == 80) script::call("Game.OnDNAMechApproached", {kSeal, 4});
        if (since == 80 && seal()) {
            MemoryStream none;
            seal()->explained(none);
        }
        if (since < 200 || !seal() || seal()->state() != CUsableComponent::kIdle || !is_free()) return false;
        items().set(StringId("ITEM_ADN"), 2);
        check(seal()->m_wants == 4 && dna_of_seal() == 0 && seal()->can_be_used(), "the seal of Area 1 wants four DNA, and she brings two");
        check(g_husks.size() > 4 && !g_husk_in_use && g_minimap->m_flashes_for < 0 && are_clear(), "no husk shines yet, and nothing flashes on the map");
        save("before");
        locks_seen();
        return true;
    }},
    {"the seal shows her", 1500, [](uint32_t since) {
        static uint32_t chosen = 0, there = 0, flashes = 0, over = 0;
        static bool opened = false;
        if (!chosen && !g_husk_is_chosen) walks_onto_seal();
        if (g_husk_is_chosen && !chosen) {
            chosen = since, first_husk = g_husk_in_use->name.c_str(), its_group = g_husk_in_use->place.c_str();
            std::printf("  after %u steps it chose %s, of %s\n", since, first_husk.c_str(), its_group.c_str());
            check(dna_of_seal() == 2 && has("ITEM_ADN") == 0 && !g_husk_in_use->m3C && std::string("s010_area1") == g_husk_in_use->map.c_str() && !shines(first_husk), "it takes both, and chooses the husk of a Metroid of this level that she hasn't met");
        }
        if (chosen && !there && g_husk_is_shown && menu().m_enough_step == 3 && looks_at(*cell_of(first_husk))) {
            there = since;
            std::printf("  the map is there %u steps later\n", there - chosen);
            check(shines(first_husk) && kept_text(g_game->m_board, "GAME", "CurrentHusk") == first_husk, "that husk shines");
            save("husk_square");
        }
        if (there && !over) press(kStart, (since - there) % 20 < 4);
        opened |= menu().m_state == CIngameMenu::kPause || menu().m_next_state == CIngameMenu::kPause;
        if (there && !flashes && flashes_at(first_husk)) flashes = since;
        if (flashes && since == flashes + 6) {
            check(menu().m_is_locked && menu().m_stay_lit.map && !menu().m_stay_lit.upper && !menu().m_stay_lit.lower && !menu().m_stay_lit.side, "the map alone stays lit");
            save("husk_flash");
        }
        if (flashes && !over && !g_husk_is_chosen) {
            over = since;
            press(kStart, false);
            std::printf("  it flashed after %u steps, and was over after %u\n", flashes - there, over - there);
            check(!opened, "START opens nothing meanwhile");
            check(!g_husk_is_shown && kept_text(g_game->m_checkpoint_board, "PLAYER", "CheckPointKey") == "DNAUsed" && kept_text(g_game->m_checkpoint_board, "GAME", "CurrentHusk") == first_husk, "it is over with a checkpoint, which has the husk");
            check(looks_at(*g_minimap->m_shown->cell(g_minimap->her_column(), g_minimap->her_row())), "the map is back at her");
        }
        return over && seal()->state() == CUsableComponent::kIdle && is_free() && !menu().m_is_locked;
    }},
    {"the pause menu", 400, [](uint32_t since) {
        if (!since) {
            const std::string seen = locks_seen();
            check(seen == "0100 0001 -", "the seal locked the HUD's panels but for the lower one, and then all but the map: " + seen);
        }
        if (!comes_out(since, "after the seal")) return false;
        check(flashes_at(first_husk) && shines(first_husk), "the ring stays on the map, and the husk shines on");
        save("back");
        return true;
    }},
    {"a save", 100, [](uint32_t since) {
        if (!since) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 1000, [](uint32_t since) {
        if (since < 100 || g_game->m_scenario_is_loading || !game_entities().m_player.get() || !is_free()) return false;
        check(g_husk_in_use && first_husk == g_husk_in_use->name.c_str() && !g_husk_is_chosen && !g_husk_is_shown && shines(first_husk) && flashes_at(first_husk), "after Continue the same husk shines, and flashes on the map");
        return true;
    }},
    {"by the husk", 200, [](uint32_t since) {
        if (since == 0 || since == 20) put(one_called(first_husk.c_str())->place.place());
        if (since == 60) check(shines(first_husk, true), "the husk shines as she stands by it"), save("by_husk");
        return since == 60;
    }},
    {"its Metroid", 1500, [](uint32_t since) {
        static uint32_t met = 0;
        static float last = -1;
        static bool turned = false;
        if (since % 100 == 0 && !met) {
            const CEntity* const group = one_called(its_group.c_str());
            const Vector3 to = group->place.place();
            const char* const intro = its_group == "SG_Alpha_001" ? "TG_Alpha_001_Intro" : its_group == "SG_Alpha_004" ? "TG_Alpha_004_Intro" : nullptr;
            const CEntity* const by = intro && since % 200 == 0 ? one_called(intro) : nullptr;
            put(by ? by->place.place() : to);
        }
        if (!met && !g_husk_in_use) met = since, std::printf("  met after %u steps, %s\n", since, metroid_here() ? "in its fight" : "before its fight");
        if (!met) return last = g_minimap->m_flashes_for, false;
        turned |= g_minimap->m_flashes_for < 0;
        if (since == met) check(!shines(first_husk) && kept_text(g_game->m_board, "GAME", "CurrentHusk").empty(), "as she meets that Metroid the husk goes dark");
        if (since < met + 40) return false;
        check(turned && last >= 0 && g_minimap->m_flashes_for < 0, "and nothing flashes on the map any longer, once the ring has faded");
        save("met");
        return true;
    }},
    {"another", 5, [](uint32_t) {
        check(choose_husk("s010_area1") && g_husk_in_use->name.c_str() != first_husk && std::string("s010_area1") == g_husk_in_use->map.c_str(), "the next that a seal chooses is another one");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("husk-in-play", 8000, 20); }
