// The game itself, without a window, with a Gamma Metroid of Area 3 that waits in its lair behind a valve: "3" for the one of s033_area3b, "6" for that of s036_area3c. Its cries can be heard. A bomb of Samus's uncovers the block that hides
// it, and it comes out and fights. In s033_area3b it is told not to attack while she is in the passage below. After a save it is no longer in there, but fights at once; then missiles take all its life. The bomb comes from the keyboard; the
// test puts her where all that is.
#include <cstring>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/inventory_component.h"

namespace {

struct Lair {
    const char* level;
    const char* waits;                               // the points that make the two
    const char* fights;
    const char* valve;
    const char* found;                               // what the blackboard keeps of it
    Vector3 stands;                                  // where she rolls up
    Vector3 ball;                                    // and lays a bomb
    Vector3 arena;
    Vector3 spares;                                  // where it is told not to attack her; 0: nowhere
};
constexpr Lair kLairs[] = {{"s033_area3b", "Gamma_003_Intro", "Gamma_003", "LE_Gamma_003_Valve", "SG_Gamma_003_Found", {3300, 4400, 0}, {3150, 4720, 0}, {1550, 5000, 0}, {1150, 4720, 0}},
                           {"s036_area3c", "SP_Gamma_006_Intro", "SP_Gamma_006", "LE_Gamma_006_Valve", "SG_Gamma_006_Found", {5850, 4950, 0}, {5850, 4950, 0}, {8100, 4900, 0}, {}}};
const Lair* lair = &kLairs[0];

struct Gamma {
    CEntity* own = nullptr;
    CGammaAIComponent* ai = nullptr;
    CGammaMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && moves && life; }
    Vector3 at() const { return own->place.place(); }
};

Gamma made_by(const char* point) {
    const CEntity* const its = thing(point);
    auto* const part = its ? dynamic_cast<CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    CEntity* const one = part ? part->m_last.get() : nullptr;
    if (!one) return {};
    return {one, dynamic_cast<CGammaAIComponent*>(one->way(Way::kAI)), dynamic_cast<CGammaMovement*>(one->way(Way::kMovement)), life_of(*one)};
}

void has(const char* item, float count) { static_cast<CInventoryComponent*>(game_entities().m_first_player.get()->way(Way::kInventory))->set(StringId(item), count); }
std::string plays(const CEntity* who) {
    const auto* const its = who ? dynamic_cast<const CAnimationComponent*>(who->way(Way::kAnimation)) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }

float amount(const char* item) { return items_of_player()->amount(StringId(item)); }
bool was_found() {
    bool its = false;
    g_game->m_board.get(section_of_level(), StringId(lair->found), &its);
    return its;
}

int32_t cries = 0;                                   // so often it began to wait for the next

const Part kParts[] = {
    {"it waits", 900, [](uint32_t since) {
        static float before = 0;
        if (since == 0)
            for (const char* const each : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB", "ITEM_VARIA_SUIT"}) has(each, 1);
        is_well();
        if (since == 30) stands_at(her(), lair->stands.x, lair->stands.y);
        const Gamma it = made_by(lair->waits);
        if (since < 60) return false;
        if (since == 60) {
            check(it && action_has(*it.own, "Gamma In Lair") && !it.ai->m_fights && !made_by(lair->fights) && !was_found(), "it is in its lair and doesn't fight, and nobody has found it");
            save(std::string("lair_") + lair->level + "_waits");
        }
        if (it.ai->m_since_cry < before) ++cries, check(it.ai->m_cries_at >= 4 && it.ai->m_cries_at <= 8, "it cries, and will again in 4 to 8 seconds");
        before = it.ai->m_since_cry;
        return cries == 2;
    }},
    {"she lays a bomb", 600, [](uint32_t since) {
        is_well();
        if (!is_ball()) return press(since % 16 < 6 ? std::vector{kDown} : std::vector<SDL_Scancode>{}), false;
        static uint32_t rolled = 0;
        if (!rolled) rolled = since, stands_at(her(), lair->ball.x, lair->ball.y);
        press((since - rolled) % 40 < 4 && since > rolled + 10 ? std::vector{kFires} : std::vector<SDL_Scancode>{});
        if (!was_found()) return false;
        press({});
        std::printf("  found after %u steps, she is at %.0f %.0f\n", since, double(here().x), double(here().y));
        return true;
    }},
    {"it comes", 400, [](uint32_t since) {
        is_well();
        press({});
        const Gamma it = made_by(lair->waits);
        if (since == 5) check(plays(thing(lair->valve)) == "use" && plays(it.own) == "waitinginlairendpre", "the valve opens, and it stirs");
        if (since % 10 == 0 && since < 130) save(std::string("lair_") + lair->level + "_comes_" + std::to_string(since));
        static std::string was;
        if (const std::string now = plays(it.own); now != was) std::printf("  %u: %s at %.0f %.0f\n", since, now.c_str(), double(it.at().x), double(it.at().y)), was = now;
        if (since == 60) stands_at(her(), lair->arena.x, lair->arena.y);
        if (!it.ai->m_fights) return false;
        std::printf("  it is at %.0f %.0f, life %.0f\n", double(it.at().x), double(it.at().y), double(it.life->life()));
        return true;
    }},
    {"where it doesn't attack", 700, [](uint32_t since) {
        is_well();
        const Gamma it = made_by(lair->waits);
        if (lair->spares.x == 0) return true;
        static uint32_t spared = 0;
        if (since == 0) stands_at(her(), lair->spares.x, lair->spares.y);
        if (!spared && !it.ai->m_no_attacks) return false;
        if (!spared) spared = since, check(true, "below, it is told not to attack"), stands_at(her(), lair->arena.x, lair->arena.y);
        if (since < spared + 30) return false;
        check(!it.ai->m_no_attacks, "back in the cave it may again");
        return true;
    }},
    {"from a save", 1500, [](uint32_t since) {
        is_well();
        press({});
        if (since == 0) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}) && g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the game is saved, and goes on from its files");
        if (since < 200) return false;
        if (since == 200) stands_at(her(), lair->arena.x, lair->arena.y);
        const Gamma it = made_by(lair->fights);
        if (!it || !it.ai->m_fights) return false;
        std::printf("  after %u steps it is at %.0f %.0f, life %.0f\n", since, double(it.at().x), double(it.at().y), double(it.life->life()));
        check(!made_by(lair->waits) && was_found(), "it is no longer in its lair, but fights at once as she comes");
        save(std::string("lair_") + lair->level + "_again");
        return true;
    }},
    {"it dies", 900, [](uint32_t since) {
        is_well();
        static int32_t before = 0;
        const Gamma it = made_by(lair->fights);
        if (since == 0) {
            before = int32_t(amount("ITEM_METROID_COUNT"));
            for (int left = 40; left > 0 && !it.life->is_dead(); --left) {
                Hit hit;
                hit.m_damage = 100, hit.m_kinds = kMissile;
                hit.m_by = game_entities().m_player.get();
                hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("core"));
                it.life->hit(hit);
            }
            check(it.life->is_dead(), "missiles kill it");
        }
        if (since == 60) save(std::string("lair_") + lair->level + "_dies");
        if (amount("ITEM_METROID_COUNT") == float(before)) return false;
        check(int32_t(amount("ITEM_METROID_COUNT")) == before + 1 && amount("ITEM_ADN") == 1, "she has its DNA, and it is counted");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(lair->level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) {
        check(false, std::string(part.name) + ": it takes too long");
        now = parts.size();
        return;
    }
    if (!part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main(int count, char** arguments) {
    if (count > 1 && std::strcmp(arguments[1], "6") == 0) lair = &kLairs[1];
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(6000, lair == &kLairs[0] ? 11 : 9);
}
