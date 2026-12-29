// The game itself, without a window, with what comes of a blow against the first Metroid's ram, and all that Samus does comes from the keyboard. She stands still as it rams her and strikes as it is near: it
// takes nothing from her, stops before her, level with her, and is open to her for a while. The first time she lets that pass. The next time she fires a missile: she has hold of it, both play the same
// action, and the missiles that she goes on firing hurt it more, until it is let go, turned around, and fights on.
#include "alpha_by_keys.h"

#include "game/camera/animated_camera.h"
#include "game/world/animation_component.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"

namespace {

const char* action_of(const CEntity& who) {
    const CAnimationComponent* const its = animation_of(who);
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

int32_t missiles() { return int32_t(items_of_player()->amount(StringId("ITEM_WEAPON_MISSILE_CURRENT"))); }
// Whether the hold's file moves the camera, around the Metroid.
bool camera_is_around(const CEntity& whom) {
    const auto* const its = dynamic_cast<const CAnimatedCameraCtrl*>(game_camera(game_entities())->first());
    return its && its->m_around.get() == &whom && its->m_file == StringId("actors/characters/alpha/cameras/grabsamusalpha.bccam");
}
bool ai_is_on(const Alpha& it) { return it.ai->is_enabled && it.own->way(Way::kMovement)->is_enabled; }

// She strikes as it is near: from farther off the blow is over before it comes. True once that has countered it; its energy and hers stay as they were.
bool counters_it(uint32_t since) {
    static uint32_t struck = 0;
    static float hers = 0;
    if (since == 0) struck = 0;
    const Alpha it = alpha();
    if (it.ai->m_ram.m_state == State::kRams && !struck && std::fabs(it.at().x - here().x) < 760) struck = since, hers = energy();
    press(struck && since - struck < 4 ? std::vector{kStrikes} : std::vector<SDL_Scancode>{});
    if (!struck || since < struck + 12) return false;
    check(energy() == hers && std::string(action_of(her())) == "block", "she strikes it back and loses nothing");
    check(std::string(action_of(*it.own)) == "attacksynchrofail" && std::fabs(it.at().x - here().x) > 100, "it stops before her");
    check(grab_of(*it.own)->m_is_ready && !grab_of(*it.own)->is_in_grab() && it.ai->m_was_countered, "it is open to her");
    return true;
}

const Part kParts[] = {
    {"she comes to it", 400, she_comes_to_it},
    {"she strikes it back", 900, counters_it},
    {"she lets it go by", 200, [](uint32_t) {
        press({});
        const Alpha it = alpha();
        if (grab_of(*it.own)->m_is_ready) return false;
        check(std::string(action_of(*it.own)) == "attacksynchronograbfail", "it is open for a while only");
        return true;
    }},
    {"she strikes it back again", 1500, counters_it},
    {"she fires at it", 100, [](uint32_t since) {
        const Alpha it = alpha();
        press(since % 8 < 3 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
        const CGrabComponent& its = *grab_of(*it.own);
        if (!its.is_in_grab()) return false;
        check(its.m_holder.get() == &her() && grab_of(her())->m_target.get() == it.own, "she has hold of it");
        check(std::string(action_of(her())) == "grabsamusalpha" && std::string(action_of(*it.own)) == "grabsamusalpha", "both play the hold");
        return true;
    }},
    {"she shoots it as she holds it", 200, [](uint32_t since) {
        static Vector3 stood{0, 0, 0};
        static float had = 0, hers = 0, side = 0;
        static int32_t left = 0;
        static uint32_t around = 0;
        const Alpha it = alpha();
        if (since == 0) stood = here(), had = it.life->life(), hers = energy(), left = missiles(), around = 0, side = it.own->place.angles().y;
        press(since % 26 >= 3 && since % 26 < 6 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});   // let go first: it may be down from before
        if (since == 14 || since == 30 || since == 60) save("grip_" + std::to_string(since));
        around += camera_is_around(*it.own);
        if (grab_of(*it.own)->is_in_grab()) return false;
        std::printf("  held for %u steps, the camera around it for %u; %d missiles took %.0f\n", since, around, left - missiles(), double(had - it.life->life()));
        check(around + 5 > since, "the camera goes around it");
        check(since > 70, "it lasts as long as its action");
        check(left - missiles() >= 3 && had - it.life->life() >= 300 && !it.life->is_dead(), "each missile takes 100 from it");
        check(energy() == hers && std::hypot(here().x - stood.x, here().y - stood.y) < 5, "she stands where she stood and loses nothing");
        check(it.own->place.angles().y * side < 0 && ai_is_on(it), "it is let go and turned around");
        return true;
    }},
    {"it fights on", 900, [](uint32_t) {
        press({});
        if (alpha().ai->m_ram.m_state != State::kRams) return false;
        check(fight_is_on(alpha()) && !camera_is_around(*alpha().own), "it rams again, and the camera is hers");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(2600, 17); }
