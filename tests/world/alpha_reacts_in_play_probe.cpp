// The game itself, without a window, with what the Ice Beam and Super Missiles do to the first Alpha Metroid. All that Samus does comes from the keyboard; the test gives her the two weapons and keeps her
// well. She shoots it with a charged Ice Beam: it staggers, is in ice, and goes slower until the ice falls off. Then a Super Missile throws it.
#include "alpha_by_keys.h"

#include "game/graphics/held_effect.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"

namespace {

using Frozen = CAlphaAIComponent::Frozen;

void has(const char* item, float count) { static_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId(item), count); }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }
bool is_seen(const Alpha& it, const char* effect) {
    auto* const effects = dynamic_cast<CFXComponent*>(it.own->way(Way::kFX));
    const HeldEffect* const its = effects ? effects->effect(StringId(effect)) : nullptr;
    return its && its->m_object.m_on;
}
Vector3 speed_of(const Alpha& it) { return dynamic_cast<CMovementComponent*>(it.own->way(Way::kMovement))->speed; }

const Part kParts[] = {
    {"she comes to it", 400, she_comes_to_it},
    {"she freezes it", 1500, [](uint32_t since) {
        static uint32_t held = 0;
        const Alpha it = alpha();
        is_well(), it.life->set_life(it.life->most(), false);
        if (since == 0) has("ITEM_WEAPON_ICE_BEAM", 1), has("ITEM_WEAPON_CHARGE_BEAM", 1);
        if (since < 4) return press({kSwitchesBeam}), false;
        if (it.ai->m_frozen == Frozen::kByCharged) {
            press({});
            std::printf("  frozen for %.2f seconds, at %.2f of its speed\n", double(it.ai->m_frozen_left), double(it.ai->speed_factor()));
            check((plays_action(*it.own, "frozenimpact") || plays_action(*it.own, "attackelectricminesfrozenimpact")) && std::hypot(speed_of(it).x, speed_of(it).y) > 0, "a charged shot of the Ice Beam throws it back");
            check(it.ai->speed_factor() < 0.9f, "and makes it slower");
            return true;
        }
        bool in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
        if (held < 90 || !in_line) ++held, keys.push_back(kFires); else held = 0;
        press(keys);
        return false;
    }},
    {"it thaws", 1200, [](uint32_t since) {
        static uint32_t ice = 0;
        const Alpha it = alpha();
        is_well();
        press({});
        ice += is_seen(it, "icemodel");
        static bool heard = false;
        heard |= sounds_heard_of(StringId("generic/freezed_bosses_loop.wav")) > 0;
        if (since % 15 == 5) save("alpha_ice_" + std::to_string(since));
        if (it.ai->m_frozen != Frozen::kNot) return false;
        std::printf("  thawed after %u steps, in ice for %u\n", since, ice);
        save("alpha_thaws");
        check(ice > 30 && !is_seen(it, "icemodel"), "it is seen in ice, which falls off");
        check(heard, "the ice is heard meanwhile");
        check(it.ai->speed_factor() >= 1, "and is as fast as before");
        return true;
    }},
    {"a Super Missile throws it", 1500, [](uint32_t since) {
        static uint32_t fired = 0, thrown = 0;
        static float life = 0;
        const Alpha it = alpha();
        is_well();
        if (since == 0) has("ITEM_WEAPON_SUPER_MISSILE_MAX", 9), has("ITEM_WEAPON_SUPER_MISSILE_CURRENT", 9), it.life->set_life(it.life->most(), false), life = it.life->most();
        const bool corner = plays_action(*it.own, "staggercorner");
        if (!thrown && (corner || plays_action(*it.own, "stagger"))) {
            thrown = since;
            const Vector3 fast = speed_of(it);
            std::printf("  thrown at step %u%s: %.0f, %.0f a second; it took %.0f\n", since, corner ? " with no room" : "", double(fast.x), double(fast.y), double(life - it.life->life()));
            check(life > it.life->life() && fast.y > 0 && std::hypot(fast.x, fast.y) > 300, "a Super Missile throws it up and away from her");
            check(corner ? it.ai->m_thrown_for > 0 : it.ai->m_speed.m_wanted > 1, corner ? "not again for a time, as it has no room" : "and it is faster for a time");
        }
        if (thrown && since % 4 == 0 && since < thrown + 24) save("alpha_thrown_" + std::to_string(since - thrown));
        if (thrown) return press({}), since > thrown + 30;
        it.life->set_life(life, false);              // of one that doesn't throw it
        bool in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(it.at(), &in_line);
        keys.push_back(kSupers);
        if (since > 20 && since - fired > 40 && in_line) fired = since;
        if (fired && since - fired < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(4500, 9); }
