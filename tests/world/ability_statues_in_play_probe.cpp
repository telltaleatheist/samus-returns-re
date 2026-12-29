// The game itself, without a window: how the Beam Burst, the Lightning Armor and the Phase Drift are taken from their statues. The first one's hall is hidden by a black cover until a way into it is open: from the shaft below
// Samus shoots a block out of the ceiling, and the cover goes. She rolls into the statue's mouth as the ball, and so into the Phase Drift's; to the Lightning Armor's she walks. Each time its cutscene plays, begun by the item's script, and then
// the ability's message comes. Where the scenes end was worked out from their files alone. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"
#include "new_item_page.h"

#include "game/graphics/material.h"
#include "game/graphics/model_object.h"
#include "game/resource/model_file.h"

namespace {

struct Statue {
    const char *level, *item, *ability, *name;
    Vector3 from;                                    // where she is put before it
    bool as_ball;
    float x, y;                                      // of her middle joint at the end
};
constexpr Statue kStatues[] = {
    {"s030_area3", "LE_SpecialAbility_EnergyWave", "ITEM_SPECIAL_ENERGY_ENERGY_WAVE", "the Beam Burst's statue", {-18300, 8800, 0}, true, -16732.3f, 8809.7f},
    {"s028_area2c", "LE_SpecialAbility_EnergyShield", "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", "the Lightning Armor's statue", {6100, -2200, 0}, false, 5432.3f, -2290.3f},
    {"s060_area6", "LE_SpecialAbility_PhaseDisplacement", "ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT", "the Phase Drift's statue", {-4300, -6840, 0}, true, -3032.3f, -6990.3f},
};
constexpr Vector3 kUnderBlocks{-18080, 7760, 0};

void fire(bool held) {
    static bool is_held = false;
    if (std::exchange(is_held, held) == held) return;
    SDL_Event key{};
    key.type = held ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    key.key.scancode = SDL_SCANCODE_J, key.key.down = held;
    SDL_PushEvent(&key);
}

// The black covers of places that she hasn't opened yet, by their material: how many are seen.
int covers() {
    uint32_t count = 0;
    int seen = 0;
    PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
    for (uint32_t i = 0; i < count; ++i) {
        const auto* const its = dynamic_cast<ModelInPass*>(all[i]);
        const ModelObject* const model = its && its->m_on ? its->m_item->model() : nullptr;
        seen += model && !model->m_materials.empty() && model->m_materials[0].m_from && std::string_view(model->m_materials[0].m_from->name).starts_with("MP_Vignette");
    }
    return seen;
}

template <int kWhich> bool level(uint32_t since) {
    constexpr Statue its = kStatues[kWhich];
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(its.level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || g_game->m_scenario_is_loading || std::string(its.level) != g_game->m_scenario.c_str() || !one_called(its.item)) return false;
    script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
    put(kWhich == 0 ? kUnderBlocks : its.from);
    return true;
}

bool opens(uint32_t since) {
    static int before = 0;
    push(0, since > 60 ? 1 : 0);
    if (since < 70) return before = covers(), false;
    fire(since % 16 < 3);
    if (since < 120) return false;
    fire(false), save("blocks");
    std::printf("  covers in the level: %d, then %d\n", before, covers());
    return check(before > 1 && before - covers() == 1, "the hall's cover goes with the first block that she shoots out below it, and no other does"), true;
}

template <int kWhich> bool takes(uint32_t since) {
    constexpr Statue its = kStatues[kWhich];
    const std::string name = its.name;
    static Watch scene;
    static bool was_ball = false;
    if (!since) put(its.from);
    if (since == 60) save("statue_" + std::to_string(kWhich));
    if (!scene.began) {
        if (its.as_ball && since > 105 && since < 140) push(0, since % 12 < 6 ? -1 : 0);
        else if (since > (its.as_ball && since >= 100 ? 150u : 70u)) push(1, 0);
        if (!g_cutscenes.plays()) return was_ball = &who() == game_entities().m_second_player.get(), false;
        scene.began = since;
        check(has(its.ability) == 1 && was_ball == its.as_ball, name + ": as she touches the ability she has it, and its cutscene begins");
    }
    if (g_cutscenes.plays()) {
        scene.look(since);
        if ((since - scene.began) % 12 == 0) save("scene_" + std::to_string(kWhich) + "_" + std::to_string(100 + since - scene.began));
        return false;
    }
    if (!scene.over) {
        scene.over = since, scene.take_ends(since);
        check(scene.is(name, {117}, {"01 morphball 0-29", "01 samus 29-117", "01 statue 0-117"}), name + ": it is seen whole, first the ball, then she herself");
        check(stands_at(its.x, its.y) && &who() == game_entities().m_first_player.get() && is_seen(*one_called("LE_SpecialEnergy_Statue")), name + ": she stands where it ends, and the level's statue is seen again");
    }
    if (since < scene.over + 60) return false;
    save("message_" + std::to_string(kWhich));
    return check(menu().m_message.m_is_open && !camera_plays(), name + ": the level's camera has her again, and the ability's message is there"), true;
}

bool reads(uint32_t since) {
    const bool page = is_on_new_page(menu());
    press_a((menu().m_message.m_is_open || page) && !new_page_is_read(menu()) && since % 8 < 4), press_b(new_page_is_read(menu()) && since % 8 < 4);
    return since > 60 && !menu().m_message.m_is_open && !page && menu().m_state == CIngameMenu::kPlay;
}

const std::vector<Part> kParts = {
    {"to Area 3", 900, level<0>}, {"opens the way", 200, opens}, {"the Beam Burst", 600, takes<0>}, {"the message is read", 600, reads},
    {"to Area 2", 900, level<1>}, {"the Lightning Armor", 600, takes<1>}, {"its message is read", 600, reads},
    {"to Area 6", 900, level<2>}, {"the Phase Drift", 600, takes<2>}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("ability-statues", 6300, 1 + 1 + 3 * 4); }
