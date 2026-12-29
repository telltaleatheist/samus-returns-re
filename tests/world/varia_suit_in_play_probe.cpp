// The game itself, without a window, in the third level of Area 2: Samus shoots the sphere with the Varia Suit, walks into the suit, the picture goes white, the cutscene plays from its beginning to its end and she stands where it
// ends, in the suit, with a message; and then in heat, which hurt her before. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"
#include "new_item_page.h"

#include "game/graphics/model_object.h"
#include "game/graphics/model_in_pass.h"
#include "game/world/gun_component.h"
#include "game/world/pickable_component.h"
#include "game/world/samus_model.h"
#include "platform/system/close_request.h"

namespace {

constexpr const char *kLevel = "s025_area2b", *kSphere = "LE_PowerUp_VariaSuite", *kSuit = "ITEM_VARIA_SUIT";
constexpr Vector3 kBeside{-2350, -640, 0}, kLandmark{-2300, -600, 0}, kHeat{-8500, -2600, 0};

bool is_in_level() { return std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
std::string looks_as() { return static_cast<const CSamusModelUpdaterComponent*>(who().way(Way::kModelUpdater))->alias(); }
// Her arm cannon has the color of the beam that is chosen.
bool cannon_has_color() {
    const auto* const guns = static_cast<const CGunComponent*>(who().way(Way::kGun));
    const ModelObject* const model = who().way(Way::kModelUpdater)->drawn_model()->model();
    const int32_t cannon = model->find_material(StringId("MP_SamusMtl00_31"));
    return cannon >= 0 && guns->m_gun && std::equal(guns->m_gun->m_color, guns->m_gun->m_color + 4, model->m_materials[size_t(cannon)].m_mix[0]);
}
bool start_is_forbidden() { return g_game->find_mode(String("INGAME"))->m_start_is_forbidden; }
const CPickableSuitComponent* the_suit() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (const auto* const its = dynamic_cast<const CPickableSuitComponent*>(one->part(StringId("PICKABLE")))) return its;
    return nullptr;
}
bool in_heat(uint32_t since) {
    if (!since) put(kHeat), life().set_life(life().m_most, false);
    // An icicle hangs there whose creature would fall on her and hurt her too.
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->on && std::string_view(one->name.c_str()).find("rockicicle") != std::string_view::npos) one->turn(false);
    return since > 90;
}

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        return since > 60 && is_in_level();
    }},
    {"heat without it", 200, [](uint32_t since) {
        if (!in_heat(since)) return false;
        check(life().m_life < life().m_most && looks_as() == "Default", "without the suit the heat hurts her");
        return true;
    }},
    {"the sphere", 200, [](uint32_t since) {
        if (!since) put(kBeside), life().set_life(life().m_most, false);
        if (since == 60) check(one_called(kSphere) && has(kSuit) == 0, "the sphere is there");
        SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[3][0]), since > 60 && since % 16 < 8 && one_called(kSphere));
        SDL_UpdateJoysticks();
        if (since < 120) return false;
        std::printf("  sphere %d, suit %d\n", one_called(kSphere) != nullptr, the_suit() != nullptr);
        check(cannon_has_color(), "her arm cannon has the color of her beam");
        check(!one_called(kSphere) && the_suit() && the_suit()->entity->on, "a shot breaks it, and the suit is there");
        save("varia_suit_lies");
        return true;
    }},
    {"she takes it", 700, [](uint32_t since) {
        static uint32_t taken = 0, white = 0, stood = 0, forbidden = 0;
        static bool there = true;
        static Watch watch;
        const CPickableSuitComponent* const suit = the_suit();
        if (!taken && since < 60) push(1, 0);
        if (!taken && has(kSuit) > 0) taken = since;
        if (!taken) return false;
        const ScreenFade& fade = g_game->m_first_fade;
        white += fade.m_is_out && fade.m_rectangle->m_to.r == 1, stood += g_game->is_paused(), forbidden += start_is_forbidden();
        if (since < taken + 10) there &= suit && suit->entity->on;
        if (g_cutscenes.plays()) watch.look(since);
        else if (!watch.over && !watch.take.empty()) watch.over = since, watch.take_ends(since);
        if (!menu().m_message.m_is_open) return false;
        check(watch.is("the Varia Suit", {136, 43, 36, 36, 147}, {"01 samuspower 0-136", "01 planefade 0-136", "02 samus 0-43", "02 planefade 0-43", "03 samus 0-36", "04 samus 0-36", "05 samus 0-147"}), "its cutscene plays: five takes, with Samus in all of them");
        std::printf("  taken after %u steps, white for %u, the game stood for %u, Start did nothing for %u, the message after %u\n", taken, white, stood, forbidden, since - taken);
        check(white > 0 && stood >= 14 && there, "the picture goes white and the game stands still for half a second, with the suit still there");
        check(forbidden > 0 && !start_is_forbidden(), "Start does nothing until the cutscene is over");
        check(!suit || !suit->entity->on, "the suit is gone then");
        const Vector3 now = at();
        std::printf("  she is at %.1f %.1f, and looks %.0f\n", double(now.x), double(now.y), double(static_cast<const CMovementComponent*>(who().way(Way::kMovement))->look.x));
        check(now.x == kLandmark.x && now.y < kLandmark.y && now.y > kLandmark.y - 150 && static_cast<const CMovementComponent*>(who().way(Way::kMovement))->look.x == -1, "she stands where the cutscene ends, and looks to the left");
        check(looks_as() == "Varia" && cannon_has_color(), "she wears the suit, and the cannon of that has the color too");
        float kept = 0;
        g_game->m_checkpoint_board.get(StringId("PLAYER_INVENTORY").hash(), StringId(kSuit), &kept);
        check(kept == 1, "a checkpoint is kept in which she has it");
        return true;
    }},
    {"the message", 400, [](uint32_t since) {
        if (since == 60) save("varia_suit_message");
        press_a(since > 200 && since % 8 < 4);
        return !menu().m_message.m_is_open;
    }},
    {"its page", 400, [](uint32_t since) {
        if (!since) check(is_on_new_page(menu()), "the message leads to the page with what is new");
        if (since == 30) save("varia_suit_page"), check(menu().m_samus_picture.get()->m_picture_name == "Samus_Varia" && menu().m_long_text.get()->m_given == u"#GUI_STATUS_VARIASUIT", "she wears it there, and it is told of");
        press_a(since > 30 && since % 8 < 4 && !new_page_is_read(menu()));
        press_b(since % 8 < 4 && new_page_is_read(menu()));
        if (is_on_new_page(menu())) return false;
        press_a(false), press_b(false);
        return true;
    }},
    {"she walks on", 90, [](uint32_t since) {
        press_a(false);
        if (since == 30) save("varia_suit");
        if (since > 30) push(-1, 0);
        if (since < 60) return false;
        check(at().x < kLandmark.x - 200, "and she can walk on");
        return true;
    }},
    {"heat with it", 200, [](uint32_t since) {
        if (since == 60) save("varia_suit_heat");
        if (!in_heat(since)) return false;
        check(life().m_life == life().m_most, "the heat does nothing to her now");
        return true;
    }},
};

void each_step() {
    if (wrong) request_close();                      // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("varia-suit-in-play", 2800, 16); }
