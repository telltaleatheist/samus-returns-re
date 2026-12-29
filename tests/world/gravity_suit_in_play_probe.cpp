// The game itself, without a window, in Area 6: Samus shoots the sphere of the Gravity Suit and takes the suit, its cutscene plays, begun by the item's script, and she wears it. Then the scene plays once more and is skipped by START pressed
// twice, as she has seen it. How long the takes are and who is in them was worked out from their files alone. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"
#include "new_item_page.h"

#include "game/world/samus_model.h"

namespace {

constexpr const char *kLevel = "s067_area6c", *kSuit = "ITEM_GRAVITY_SUIT", *kSphere = "LE_PowerUp_GravitySuite";
constexpr Vector3 kBefore{-6900, 7400, 0};

CSamusModelUpdaterComponent& model() { return *static_cast<CSamusModelUpdaterComponent*>(who().way(Way::kModelUpdater)); }
std::string looks_as() { return model().alias(); }

bool level(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str()) return false;
    script::call("Game.SetItemAmount", {"Samus", "ITEM_VARIA_SUIT", 1.0f});
    return model().choose_model(), true;
}

bool shoots_sphere(uint32_t since) {
    if (!since) put(kBefore, -1);
    if (since > 10 && since < 40) push(-1, 0);
    if (since == 50) save("sphere"), std::printf("  sphere %d, suit %.0f, looks %s\n", one_called(kSphere) != nullptr, double(has(kSuit)), looks_as().c_str()), check(one_called(kSphere) && has(kSuit) == 0 && looks_as() == "Varia", "the sphere is there, and she wears the Varia Suit");
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[3][0]), since > 50 && since % 16 < 8 && one_called(kSphere));
    SDL_UpdateJoysticks();
    if (since < 150) return false;
    return check(!one_called(kSphere) && has(kSuit) == 0, "a shot breaks it"), true;
}

bool takes_suit(uint32_t since) {
    static Watch scene;
    if (has(kSuit) == 0 && since < 90) push(-1, 0);
    if (g_cutscenes.plays()) {
        if (!scene.began) scene.began = since;
        scene.look(since);
        if ((since - scene.began) % 12 == 0) save("suit_" + std::to_string(100 + since - scene.began));
        return false;
    }
    if (scene.began && !scene.over) scene.over = since, scene.take_ends(since);
    if (!scene.over || since < scene.over + 60) return false;
    check(scene.is("the Gravity Suit's", {136, 43, 36, 36, 147}, {"01 samusvaria 0-136", "01 planefade 0-136", "02 samus 0-43", "02 planefade 0-43", "03 samus 0-36", "04 samus 0-36", "05 samus 0-147"}),
          "its cutscene plays: five takes, in the first of which she wears the Varia Suit");
    save("message");
    return check(has(kSuit) == 1 && looks_as() == "Gravity" && is_seen(who()) && menu().m_message.m_is_open && !camera_plays(), "she wears the Gravity Suit, the level's camera has her again, and the suit's message is there"), true;
}

bool reads(uint32_t since) {
    const bool page = is_on_new_page(menu());
    press_a((menu().m_message.m_is_open || page) && !new_page_is_read(menu()) && since % 8 < 4), press_b(new_page_is_read(menu()) && since % 8 < 4);
    return since > 60 && !menu().m_message.m_is_open && !page && menu().m_state == CIngameMenu::kPlay;
}

bool skips(uint32_t since) {
    static uint32_t began = 0;
    if (since == 30) script::call("Game.LaunchCutscene", {"cutscenes/gravitysuit/takes/01/gravitysuit01.bmscu"});
    if (g_cutscenes.plays() && !began) began = since;
    if (!began) return false;
    press(SDL_GAMEPAD_BUTTON_START, g_cutscenes.plays() && (since == began + 40 || since == began + 41 || since == began + 50 || since == began + 51));
    if (g_cutscenes.plays()) return false;
    std::printf("  over after %u steps\n", since - began);
    return check(since - began < 136 && is_seen(who()) && looks_as() == "Gravity", "once it was seen it can be skipped"), true;
}

const std::vector<Part> kParts = {{"the level", 900, level}, {"the sphere", 300, shoots_sphere}, {"the Gravity Suit", 900, takes_suit}, {"it is read", 900, reads}, {"skipped", 600, skips}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("gravity-suit-in-play", 3500, 6); }
