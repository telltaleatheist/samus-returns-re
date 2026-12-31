// The game itself, without a window, with the Queen of Area 10 and the Spider Boost, by the buttons: the ball holds on to the far wall, a Power Bomb shoots it at her head. While she breathes an arc of plasma that has her stagger,
// and the arc is over; while she rests it does nothing to her. The ball is thrown back either time, and isn't hurt. The argument is what the random numbers begin with, and moves how high up the wall it holds on.
// With MSR_PICTURES, a folder, pictures of it are saved there, which asks the graphics card. The dump is MSR_DUMP's.
#include "queen_in_play.h"

namespace {

// Up the far wall as the Spider Ball, and there a Power Bomb.
struct Boost {
    bool holds = false, staggers = false, is_thrown_back = false;
    uint32_t held = 0, steps = 0, after = 0;         // steps: since she breathes, or it holds on; of the flight; since that
    float from = 0, nearest = 0, life = 0, energy_before = 0;
    size_t arcs = 0;                                 // as the flight begins
};
Boost boost;
bool shot_at_her(uint32_t since, bool as_she_breathes, const std::string& picture) {
    const Queen it = queen();
    if (since == 0) boost = {}, keeps_her_well(), script::call("Game.SetItemAmount", {"Samus", "ITEM_SPIDER_BALL", 1.0f}), stands_at(her(), 1300, 11330);
    if (!boost.holds) {
        press(since < 5 && !is_ball() ? std::vector{kBall} : since < 30 ? kNone : std::vector{kFreely, kRight});
        boost.holds = ball() && ball()->moves_as == BallWay::kHolds && here().x > 1300 && here().y > 11600 + shifted();
        if (boost.holds && as_she_breathes) only(it, it.ai->m_floor);
        boost.life = it.life->life(), boost.energy_before = energy();
        return false;
    }
    if (!as_she_breathes || plays(it, "attackplasmaarcfloor")) ++boost.held;
    const uint32_t now = boost.held - (as_she_breathes ? 45 : 5);
    press(now < 20 ? now >= 8 && now < 12 ? std::vector{kFreely, kMissiles, kFires} : std::vector{kFreely, kMissiles} : std::vector{kFreely});
    if (ball() && ball()->moves_as == BallWay::kFlies) {
        if (!boost.steps++) boost.from = here().x, boost.arcs = it.ai->m_arcs.size();
        boost.nearest = here().x;
        save(picture + "_" + std::to_string(100 + boost.steps));
        return false;
    }
    if (!boost.steps) return false;
    boost.staggers |= plays(it, "staggerspiderimpulse");
    if (boost.after++ == 10) boost.is_thrown_back = here().x > boost.nearest + 100, save(picture + "_after");
    if (boost.after < 60) return false;
    std::printf("  from %.0f to %.0f in %u steps, she plays %s, arcs %zu then %zu\n", double(boost.from), double(boost.nearest), boost.steps, plays(*it.own).c_str(), boost.arcs, it.ai->m_arcs.size());
    check(boost.steps > 5 && boost.from > 1400 && boost.nearest < 600, "the Power Bomb shoots it off the far wall, to her head");
    check(boost.is_thrown_back && energy() == boost.energy_before, "it is thrown back, and Samus isn't hurt");
    return true;
}

const Part kParts[] = {
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    {"she rests", 900, goes_back},
    {"as she breathes", 900, [](uint32_t since) {
        if (!shot_at_her(since, true, "queen_breathes")) return false;
        check(boost.arcs == 1 && boost.staggers && queen().ai->m_arcs.empty(), "she breathed an arc: she staggers, and the arc is over");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"as she rests", 900, [](uint32_t since) {
        if (!shot_at_her(since, false, "queen_rests")) return false;
        check(!boost.staggers && queen().life->life() == boost.life, "at rest she doesn't stagger, and loses no life");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strike), void(&is_thrown);
    return play(2500, 7);
}
