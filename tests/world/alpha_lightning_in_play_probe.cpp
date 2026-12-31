// The game itself, without a window, with an Alpha Metroid of Area 1. What Samus does comes from the keyboard; the test puts her to it, gives her missiles and keeps her well.
// While it rams three times lightning is around it: a missile doesn't hurt it then, sparks fly, and the lightning runs about the missile. Then she shoots it until it is dead.
// With a level and one of its spawn points as arguments: another one's fight.
#include "by_keys.h"

#include "game/graphics/shared_effects.h"
#include "game/world/action_tags.h"
#include "game/world/inventory_component.h"

namespace {

std::string level = "s010_area1", where = "Alpha_002";

Alpha nearest() {
    Alpha best;
    float far = 1e9f;
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points) {
            CEntity* const one = each->m_last.get();
            auto* const ai = one ? dynamic_cast<CAlphaAIComponent*>(one->way(Way::kAI)) : nullptr;
            const float way = ai ? std::hypot(one->place.place().x - here().x, one->place.place().y - here().y) : far;
            if (way < far) far = way, best = {one, ai, life_of(*one)};
        }
    return best;
}
Alpha it;

void has(const char* item, float count) { static_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId(item), count); }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false), has("ITEM_WEAPON_MISSILE_MAX", 200), has("ITEM_WEAPON_MISSILE_CURRENT", 200); }
bool is_in_lightning() { return action_has(*it.own, "FX Control"); }   // of its actions the three rams alone have it

void shoots(uint32_t since) {
    bool in_line = false;
    std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
    keys.push_back(kMissiles);
    if (in_line && since % 20 < 3) keys.push_back(kFires);
    press(keys);
}

const Part kParts[] = {
    {"the fight begins", 1500, [](uint32_t since) {
        const CEntity* const point = thing(where.c_str());
        if (!point) return check(false, "the level has that spawn point"), true;
        const Vector3 at = point->place.place();
        is_well();
        const CEntity* const scene = thing(("TG_" + where + "_Intro").c_str());   // where some of them come in a scene
        if (scene && since == 0) her().put_at(ground_under(her(), scene->place.place()));
        if (!scene && since % 300 == 0) her().put_at(ground_under(her(), {at.x + (since % 600 ? 350.0f : -350.0f), at.y, 0}));
        it = nearest();
        if (since % 60 == 0) std::printf("  at %.0f, %.0f; it is %s\n", double(here().x), double(here().y), it ? it.own->name.c_str() : "not there");
        if (it && it.ai->m_fights) return press({}), check(true, "the fight begins"), true;
        press({at.x > here().x ? kRight : kLeft});
        return false;
    }},
    {"its lightning keeps shots off", 3000, [](uint32_t since) {
        static float before = 0;
        is_well();
        if (since == 0) it.ai->m_forced_attack = StringId("TRIPLERAMMING"), it.ai->m_forced_preset = 0;
        if (!is_in_lightning()) return press({}), false;
        before = it.life->life();
        const HitResult kept = shoot(it, 4, "core"), hurt = shoot(it, 4 | 0x80, "core");
        std::printf("  at step %u in lightning; a missile: %d, one with a boost: %d, life %.0f to %.0f\n", since, int(kept), int(hurt), double(before), double(it.life->life()));
        check(kept == HitResult::kCannotBeHurt, "a missile does nothing to it in lightning");
        check(hurt == HitResult::kHurt && it.life->life() < before, "one with a boost does");
        it.ai->m_forced_attack = StringId("");
        return true;
    }},
    {"she beats it", 12000, [](uint32_t since) {
        static uint32_t lightning = 0, hit = 0;
        static float least = 1e9f;
        is_well();
        if (!it.own || it.life->is_dead()) {
            std::printf("  dead after %u steps, in lightning for %u of them\n", since, lightning);
            press({});
            check(true, "it can be beaten with missiles alone");
            return true;
        }
        if (is_in_lightning() && ++lightning < 120 && lightning % 3 == 0) save("alpha_lightning_" + std::to_string(lightning));
        if (it.life->life() < least) least = it.life->life(), hit = since;
        if (since - hit > 600) her().put_at(ground_under(her(), it.at())), hit = since;   // it is on another floor of its place
        if (since % 600 == 0) std::printf("  %u: life %.0f of %.0f\n", since, double(it.life->life()), double(it.life->most()));
        shoots(since);
        return false;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(level.c_str()), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (wrong || frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main(int count, char** given) {
    if (count > 2) level = given[1], where = given[2];
    static_cast<void>(&alpha), static_cast<void>(&door_is), static_cast<void>(&fight_is_on);
    return play(17000, 7);
}
