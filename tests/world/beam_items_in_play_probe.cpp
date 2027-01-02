// The game itself, without a window: a beam that Samus takes is in her hand at once. She breaks the spheres of the Ice Beam and of the Wave Beam and takes what is in each, and the lower screen's lit
// button shows it. With the one she starts her next level, and comes to the other with the Ice Beam in use.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"
#include "new_item_page.h"

#include "game/combat/guns.h"
#include "game/world/gun_component.h"

namespace {

struct Beam {
    const char *level, *sphere, *inside, *item, *gun, *others;
    Vector3 from;
    float side;
};
constexpr Beam kBeams[] = {
    {"s010_area1", "LE_PowerUp_IceBeam", "powerup_icebeam", "ITEM_WEAPON_ICE_BEAM", "IceBeam", "", {4129.4f + 250, 3260, 0}, -1},
    {"s025_area2b", "LE_PowerUp_WaveBeam", "powerup_wavebeam", "ITEM_WEAPON_WAVE_BEAM", "WaveBeam", "IceBeam", {-5579.5f + 250, 1180, 0}, -1},
};

CGunComponent& guns() { return *dynamic_cast<CGunComponent*>(game_entities().m_first_player.get()->way(Way::kGun)); }
std::string in_hand() { return guns().in_use()->m_name.c_str(); }
std::string lit() {
    const auto* const its = menu().m_chosen;
    return its && its->m_badge ? its->m_badge->m_picture_name.c_str() : "nothing";
}
void fire(uint32_t since) {
    if (since < 3) dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputY, static_cast<InputEvent>(since + 1), 0.0f, 1.0f});
}

template <int kWhich> bool level(uint32_t since) {
    constexpr Beam its = kBeams[kWhich];
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(its.level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || g_game->m_scenario_is_loading || std::string(its.level) != g_game->m_scenario.c_str() || !one_called(its.sphere)) return false;
    std::printf("  in %s she has the %s in her hand\n", its.level, in_hand().c_str());
    return true;
}

template <int kWhich> bool takes(uint32_t since) {
    constexpr Beam its = kBeams[kWhich];
    static std::string before;
    if (!since) {
        put(its.from, its.side), before = in_hand();
        if (*its.others && before != its.others) guns().next_gun(), before = in_hand();
    }
    if (since == 60) check(has(its.item) == 0 && before != its.gun && lit() != std::string("IconS_") + its.gun, std::string(its.sphere) + ": before it she has the " + before + " in her hand"), save(its.gun);
    if (since >= 60 && since % 30 == 0 && one_called(its.sphere)) fire(0);
    else if (since > 60) fire(since % 30);
    if (since > 110) push(its.side, 0);
    return menu().m_message.m_is_open;
}

// What it says for the first time that she has it: the beam comes to her while the message is read, and is in her hand in that same step.
template <int kWhich> bool reads(uint32_t since) {
    constexpr Beam its = kBeams[kWhich];
    static std::string as_told;
    const bool page = is_on_new_page(menu());
    press_a((menu().m_message.m_is_open || page) && !new_page_is_read(menu()) && since % 8 < 4), press_b(new_page_is_read(menu()) && since % 8 < 4);
    if (as_told.empty() && has(its.item) > 0) as_told = in_hand() + ", " + lit();
    if (since <= 60 || menu().m_message.m_is_open || page || menu().m_state != CIngameMenu::kPlay) return false;
    save(std::string(its.gun) + "_after");
    check(as_told == std::string(its.gun) + ", IconS_" + its.gun, "in the step in which she has it, it is in her hand and lit on the lower screen: " + as_told);
    return check(in_hand() == its.gun, "and after its message and its page"), true;
}

// From a save or a checkpoint she always starts with the strongest beam of the first group in her hand, also if it was the Ice Beam before (0x002AA184).
bool saves(uint32_t since) {
    if (!since) guns().next_gun(), check(in_hand() == "IceBeam" && g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "with the Ice Beam in her hand the game is saved");
    if (since < 60) return false;
    return check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files"), true;
}
bool goes_on(uint32_t since) {
    if (since < 100) return false;
    check(has("ITEM_WEAPON_ICE_BEAM") == 1 && has("ITEM_WEAPON_WAVE_BEAM") == 1 && in_hand() == "WaveBeam", "she has both beams, and the stronger one of the others in her hand: " + in_hand());
    guns().next_gun();
    check(in_hand() == "IceBeam", "and the Ice Beam by the button"), g_game->go_back_to_checkpoint();
    return true;
}
bool goes_back(uint32_t since) { return since >= 100 && (check(in_hand() == "WaveBeam", "and so at a checkpoint: " + in_hand()), true); }

// A beam that comes while she has missiles readied: they stay in her hand, and as she lets go the new beam is there, on its button, too.
bool comes_to_missiles(uint32_t since) {
    const auto held = [](InputEvent event) { dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputR, event, 0.0f, 1.0f}); };
    static std::string with_missiles;
    if (since < 60) held(since ? InputEvent::kHeld : InputEvent::kPressed);
    if (since == 30) {
        check(guns().uses_second() && in_hand() == "Missile", "with R held she has missiles in her hand: " + in_hand());
        static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_SPAZER_BEAM"), 1);
        script::call("Game.OnPrimaryGunsPropertiesChanged");   // as the script of each thing that she takes does
    }
    if (since == 59) with_missiles = in_hand() + ", " + lit();
    if (since == 60) held(InputEvent::kReleased);
    if (since < 90) return false;
    check(with_missiles == "Missile, Icon_Missile", "the Spazer comes, and the missiles stay: " + with_missiles);
    return check(in_hand() == "SpazerBeam" && lit() == "Icon_SpazerBeam", "and as she lets go the Spazer is in her hand and lit: " + in_hand() + ", " + lit()), true;
}

const std::vector<Part> kParts = {
    {"to Area 1", 900, level<0>}, {"the Ice Beam", 500, takes<0>}, {"its message is read", 1200, reads<0>},
    {"to Area 2", 900, level<1>}, {"the Wave Beam", 500, takes<1>}, {"its message is read", 1200, reads<1>}, {"a save", 200, saves}, {"after Continue", 300, goes_on}, {"a checkpoint", 300, goes_back}, {"with missiles readied", 200, comes_to_missiles}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("beam-items", 6000, 1 + 2 * 3 + 8); }
