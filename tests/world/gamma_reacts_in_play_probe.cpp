// The game itself, without a window, with what a Super Missile does to the first Gamma Metroid of Area 2. What Samus does comes from the keyboard; the test gives her Super Missiles and keeps her well.
// One throws it as it flies, and one doesn't as it is on the ground. It dodges a missile as an Evolved one may. Then a missile meets the lightning about its core.
#include "gamma_in_play.h"

#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/inventory_component.h"

namespace {

void has(const char* item, float count) { static_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId(item), count); }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }

const char* thrown_by(const Gamma& it) {
    for (const char* const each : {"airstagger", "airstaggercorner"})
        if (plays_action(*it.own, each)) return each;
    return nullptr;
}

// Where one throws it: as it flies, unless what it does there says that none does.
bool can_be_thrown(const Gamma& it) { return it.moves->is_flying() && !action_has(*it.own, "Gamma Ignore Super Missile Reaction"); }

// Its path goes on to the same side for longer than it dodges.
bool has_way_ahead(const Gamma& it) {
    const auto* const follows = dynamic_cast<const FollowingMode*>(navigation_of(*it.own)->mode());
    return it.moves->is_flying() && follows && !follows->turns_round_within(1000);
}

// She aims at it and fires as it is in line and `may`. Whether one has hit it since the part began.
bool fires_until_it_hits(uint32_t since, const Gamma& it, float* took, bool may = true) {
    static uint32_t fired = 0;
    static float life = 0;
    is_well();
    if (since == 0) has("ITEM_WEAPON_SUPER_MISSILE_MAX", 9), has("ITEM_WEAPON_SUPER_MISSILE_CURRENT", 9), it.life->set_life(it.life->most(), false), life = it.life->life(), fired = 0;
    *took = life - it.life->life();
    if (*took > 0) return press({}), true;
    bool in_line = false;
    std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
    keys.push_back(kSupers);
    if (since > 20 && since - fired > 40 && in_line && may) fired = since;
    if (fired && since - fired < 3) keys.push_back(kFires);
    press(keys);
    return false;
}

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) {
        if (!goes_to_it(since)) return false;
        life_of(her())->m_most = 599;                // or its lightning would be her death
        return true;
    }},
    {"a Super Missile throws it", 2400, [](uint32_t since) {
        static uint32_t hit = 0;
        static bool could = false;                   // in the step before
        const Gamma it = gamma();
        float took = 0;
        if (hit) {
            if ((since - hit) % 4 == 0) save("gamma_thrown_" + std::to_string(since - hit));
            return since > hit + 30;
        }
        const bool counts = std::exchange(could, can_be_thrown(it));
        if (!fires_until_it_hits(since, it, &took, could)) return false;
        if (!counts) return it.life->set_life(it.life->most(), false), fires_until_it_hits(0, it, &took), false;   // it came down meanwhile: the next one
        hit = since;
        const char* const action = thrown_by(it);
        const Vector3 fast = it.moves->speed;
        std::printf("  hit at step %u, \"%s\": %.0f, %.0f a second; it took %.0f\n", since, action ? action : "", double(fast.x), double(fast.y), double(took));
        check(action, "a Super Missile makes it stagger in the air");
        check(std::hypot(fast.x, fast.y) > 100 && fast.y > 0, "and throws it up and away from her");
        check(action && std::string_view(action) == "airstagger" ? it.ai->m_speed.m_wanted > 1 : it.ai->m_thrown_for > 0, "it is faster then, or with no room isn't thrown again for a time");
        save("gamma_thrown_0");
        return false;
    }},
    {"one that may dodges a missile", 6000, [](uint32_t since) {
        static uint32_t dodged = 0;
        const Gamma it = gamma();
        auto& chance = const_cast<CCharClassGammaAIComponent&>(static_cast<const CCharClassGammaAIComponent&>(*it.ai->own())).m_hit_speed_chance;
        is_well();
        static float life = 0;                       // in the step before
        const float before = std::exchange(life, it.life->life());
        if (since == 0) chance = 1, dodged = 0, has("ITEM_WEAPON_MISSILE_MAX", 99), has("ITEM_WEAPON_MISSILE_CURRENT", 99);   // an Evolved one has 0.33, this one 0
        if (dodged) {
            press({});
            if ((since - dodged) % 4 == 0) save("gamma_dodges_" + std::to_string(since - dodged));
            return since > dodged + 24;
        }
        const float its_life = life;
        const bool was_hit = since && life < before;
        if (was_hit) it.life->set_life(life = it.life->most(), false);   // or it would be dead by then
        if (plays_action(*it.own, "airdodge") && was_hit) {
            dodged = since;
            std::printf("  it dodges at step %u, %.2f times as fast; the missile took %.0f\n", since, double(it.ai->m_speed.m_wanted), double(before - its_life));
            check(it.ai->m_speed.m_wanted > 1, "one that a missile hurts as it flies dodges, and is faster for a time");
            save("gamma_dodges_0");
            chance = 0;
            return false;
        }
        if (since % 600 == 0) stands_at(her(), -4850, -4870);   // under the middle of its way
        it.ai->m_landing_in = 12;                    // it stays in the air
        bool in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
        keys.push_back(kMissiles);
        if (in_line && has_way_ahead(it) && since % 20 < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
    {"it lands", 1500, [](uint32_t since) {
        const Gamma it = gamma();
        is_well();
        if (since == 0) it.ai->m_forced_attack = StringId("LANDING"), it.ai->m_forced_preset = 0;
        return !(it.moves->is_flying() || it.moves->in_air || action_has(*it.own, "Landing") || it.ai->m_path.lines() == 0);
    }},
    {"on the ground none does", 1500, [](uint32_t since) {
        const Gamma it = gamma();
        float took = 0;
        if (since == 0) it.ai->m_forced_attack = StringId("");
        if (!fires_until_it_hits(since, it, &took)) return false;
        std::printf("  hit at step %u, it took %.0f\n", since, double(took));
        check(!it.moves->is_flying() && !thrown_by(it) && it.ai->m_thrown_for == 0, "on the ground it takes the damage alone");
        return true;
    }},
    {"lightning about its core keeps a missile off", 2400, [](uint32_t since) {
        static uint32_t hit = 0;
        static float life = 0;                       // in the step before
        const Gamma it = gamma();
        is_well();
        if (since == 0) has("ITEM_WEAPON_MISSILE_MAX", 99), has("ITEM_WEAPON_MISSILE_CURRENT", 99), it.life->set_life(it.life->most(), false), hit = 0;
        if (since % 180 < 90) it.ai->m_core_protected_for = 1;   // as when it has just thawed; for good it wouldn't attack any more, and flee
        if (hit) {
            press({});
            if ((since - hit) % 3 == 0) save("gamma_kept_off_" + std::to_string(since - hit));
            if (since < hit + 21) return false;
            check(!(it.ai->m_no_sparks_for > 0), "0.3 seconds later the next may make some");
            return true;
        }
        if (it.ai->m_no_sparks_for > 0 && since > 2) {
            hit = since;
            std::printf("  hit at step %u, %.2f seconds without more\n", since, double(it.ai->m_no_sparks_for));
            check(it.ai->m_core_is_protected && it.life->life() == life, "sparks fly where a missile hits it, and it isn't hurt");
            save("gamma_kept_off_0");
            return false;
        }
        life = it.life->life();
        bool in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
        keys.push_back(kMissiles);
        if (in_line && since % 20 < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    static_cast<void>(&doors_are);
    return play(15000, 8);
}
