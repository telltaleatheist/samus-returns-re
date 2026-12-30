// The game itself, without a window, with the whole fight against the Queen of Area 10, from the fall into her room to her death, by the buttons alone and with what Samus has when she comes there on foot. Nothing is set after the fall.
// Then the scene of her death, what is counted and saved, Continue, and the way on to the Baby. The first argument is what the random numbers begin with; with a second one the end comes from missiles and not from a Power Bomb inside her.
#include "queen_player.h"

#include "game/world/scenario_entities.h"

namespace {

// As at the end of the walk through Area 10 on foot (docs/area10.md).
constexpr float kEnergy = 362, kMissilesLeft = 67;
constexpr std::pair<const char*, float> kBrings[] = {
    {"ITEM_WEAPON_MISSILE_MAX", 87}, {"ITEM_WEAPON_MISSILE_CURRENT", kMissilesLeft}, {"ITEM_WEAPON_SUPER_MISSILE_MAX", 5}, {"ITEM_WEAPON_SUPER_MISSILE_CURRENT", 5}, {"ITEM_WEAPON_POWER_BOMB_MAX", 5},
    {"ITEM_WEAPON_POWER_BOMB_CURRENT", 5}, {"ITEM_WEAPON_POWER_BOMB", 1}, {"ITEM_WEAPON_ICE_BEAM", 1}, {"ITEM_WEAPON_GRAPPLE_BEAM", 1}, {"ITEM_SPIDER_BALL", 1}, {"ITEM_SPACE_JUMP", 1}, {"ITEM_HIGH_JUMP_BOOTS", 1},
    {"ITEM_SCREW_ATTACK", 1}, {"ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", 1}, {"ITEM_MAX_SPECIAL_ENERGY", 1300}, {"ITEM_CURRENT_SPECIAL_ENERGY", 1300}};
float counted = 0;

const char* scene() { return g_cutscenes.plays() ? g_cutscenes.take().m_name.c_str() : ""; }
bool is_ready() { return g_game->m_scenario == StringId(kLevel) && !g_game->m_scenario_is_loading && game_entities().m_player.get(); }
int32_t defeated(const char* which, Blackboard& board = g_game->m_board) {
    int32_t number = 0;
    board.get(StringId("DEFEATED_ENEMIES").hash(), StringId(which), &number);
    return number;
}

bool fights(uint32_t since) {
    static float had = 0;
    static uint32_t hits = 0, thrice = 0;
    static std::set<int32_t> stages;
    static std::string last;
    sees(since);
    if (since == 0) {
        had = energy(), counted = has("ITEM_METROID_COUNT");
        std::printf("  she has %.0f energy, %.0f missiles, %.0f Super Missiles, %.0f Power Bombs, %.0f Aeion\n", double(had), double(has("ITEM_WEAPON_MISSILE_CURRENT")), double(has("ITEM_WEAPON_SUPER_MISSILE_CURRENT")),
                    double(has("ITEM_WEAPON_POWER_BOMB_CURRENT")), double(has("ITEM_CURRENT_SPECIAL_ENERGY")));
        check(had == kEnergy && has("ITEM_WEAPON_MISSILE_CURRENT") == kMissilesLeft, "she comes with what she has at the end of the way on foot");
    }
    if (energy() < had) ++hits;
    had = energy();
    if (life_of(her())->is_dead()) return check(false, "Samus lives"), tells("she died"), true;
    if (eyes.it && !eyes.it.life->is_dead()) {
        stages.insert(eyes.it.ai->m_preset);
        if (eyes.does.starts_with("stun") && !last.starts_with("stun")) ++thrice;
        last = eyes.does;
        if (since % 25 == 0) save("fight_" + std::to_string(10000 + since));
        press(plays_on());
        return false;
    }
    push(0, 0), press(kNone);
    std::printf("  the Queen is dead after %u steps; Samus was hurt %u times, went into her mouth %u times, and has %.0f energy, %.0f missiles, %.0f Power Bombs\n", since, hits, thrice, double(had),
                double(has("ITEM_WEAPON_MISSILE_CURRENT")), double(has("ITEM_WEAPON_POWER_BOMB_CURRENT")));
    check(stages.size() == 3 && thrice >= 2, "through all three stages, and into her mouth more than once");
    return true;
}

bool her_death(uint32_t since) {
    static uint32_t began = 0;
    static bool ball_is_seen = false;
    push(0, 0), press(kNone);
    if (!began) {
        if (!std::strstr(scene(), "metroidqueendeath/")) return false;
        began = since;
    }
    if (since % 20 == 0) save("death_" + std::to_string(10000 + since));
    if (g_cutscenes.plays()) {
        for (const TakeActor& each : g_cutscenes.take().m_actors) {
            const auto* const model = each.m_plays && each.m_who == StringId("morphball") ? dynamic_cast<const CModelUpdaterComponent*>(each.m_plays->m_entity->way(Way::kModelUpdater)) : nullptr;
            if (model && since > began + 5) ball_is_seen = model->m_visible;
        }
        return false;
    }
    std::printf("  the scene takes %u steps, a ball in it: %d\n", since - began, ball_is_seen);
    tells("after it");
    check(since - began > 200, "the scene of her death plays to its end");
    check(ball_is_seen == with_bombs, with_bombs ? "and has the ball that comes out of her" : "and without the ball, which wasn't in her");
    bool by_bomb = false;
    g_game->m_volatile_board.get(StringId("Boss").hash(), StringId("QueenDeadByBomb"), &by_bomb);
    check(by_bomb == with_bombs, with_bombs ? "a Power Bomb inside her did it" : "missiles did it");
    return true;
}

bool is_over(uint32_t since) {
    press(kNone);
    if (since < 120) return false;
    check(!queen(), "she is gone");
    check(has("ITEM_METROID_COUNT") == counted + 1 && defeated("Queen") == 1, "and counted");
    check(defeated("Queen", g_game->m_checkpoint_board) == 1, "the script has made a checkpoint after it");
    tells("over");
    return true;
}

bool saves(uint32_t since) {
    if (since == 0) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
    return since > 60;
}

bool goes_on(uint32_t since) {
    press(kNone);
    if (since == 0) check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
    if (since < 100 || !is_ready()) return false;
    if (since < 200) return false;
    tells("after Continue");
    save("continue");
    check(!queen() && !g_cutscenes.plays() && defeated("Queen") == 1 && has("ITEM_METROID_COUNT") == counted + 1, "the Queen stays beaten");
    return true;
}

bool finds_baby(uint32_t) {
    press({kLeft});
    if (!g_cutscenes.plays()) return false;
    check(std::strstr(scene(), "metroidhatchlingintro") != nullptr, "and the way on is open: the Baby hatches");
    return true;
}

const Part kParts[] = {
    {"falls in", 400, [](uint32_t since) {
        if (since == 0) {
            for (const auto& [item, how_many] : kBrings) script::call("Game.SetItemAmount", {"Samus", item, how_many});
            script::call("Game.OnPrimaryGunsPropertiesChanged");
            life_of(her())->set_most(399), life_of(her())->set_life(kEnergy, false);
        }
        press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone);
        return g_cutscenes.plays();
    }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    {"the fight", 11000, fights},
    {"her death", 1500, her_death},
    {"it is over", 300, is_over},
    {"a save", 100, saves},
    {"Continue", 900, goes_on},
    {"to the Baby", 700, finds_baby},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::atoi(words[1]));
    with_bombs = count < 3;
    void(&alpha), void(&fight_is_on), void(&strike);
    return play(17000, 13);
}
