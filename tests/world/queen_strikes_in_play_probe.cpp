// The game itself, without a window, with the Queen of Area 10 and what she does to someone near her: she crushes, lunges, stamps and roars, one after the other, as the test asks. Each is tried on Samus standing where it hits
// and on one who gets away by the buttons. The stamp shakes a Spider Ball off the wall and off the ceiling and ends a Spin Jump; the roar takes along Samus, the ball and her missiles.
// The argument is what the random numbers begin with, and moves where Samus stands.
#include "queen_in_play.h"

#include "game/world/attack_component.h"
#include "game/world/ball_movement.h"
#include "game/world/projectile_movement.h"

namespace {

// From now on this is the one combo that she has.
void no_attacks(const Queen& it) {
    it.ai->m_combos.end(true);
    for (auto& each : it.ai->m_combos.m_of_stage) each.clear();
}
void only(const Queen& it, CAttack& attack, float seconds = 0) {
    QueenCombos& all = it.ai->m_combos;
    no_attacks(it);
    all.create(0, "test")->m_can_repeat = true;
    all.add(0, "test", &attack, nullptr)->m_seconds = seconds;
}

// She rests at the back of the room and attacks no more.
bool goes_back(uint32_t since) {
    static uint32_t rests = 0;
    const Queen it = queen();
    keeps_her_well(), press(kNone);
    if (since == 0) no_attacks(it), rests = 0;
    if (!plays(it, "relax")) return rests = 0, false;
    if (!is_at(it, 0)) return only(it, it.ai->m_walk_back), false;
    no_attacks(it);
    return ++rests > 30;
}

constexpr float kWall = 1458;                        // where the far one of her room stops Samus
float shifted() { return 12 * float(first_number); }
CMorphBallMovement* ball() { return is_ball() ? dynamic_cast<CMorphBallMovement*>(her().way(Way::kMorphBallMovement)) : nullptr; }
bool is_thrown() { return plays(her()).rfind("impact", 0) == 0; }

// One attack from its beginning to its end.
struct Strike {
    bool began = false, thrown = false;
    uint32_t at = 0;                                 // steps since it began
    float energy_before = 0, x = 0;

    // Whether it is over. `stands`: where Samus is as it begins; `runs`: what she holds from then on.
    bool goes(uint32_t since, CAttack& attack, const char* action, float stands, const std::vector<SDL_Scancode>& runs, const char* picture, float seconds = 0) {
        const Queen it = queen();
        if (since == 0) *this = {}, only(it, attack, seconds), keeps_her_well(), press(kNone), stands_at(her(), stands, 11330);
        return goes_on(action, runs, picture);
    }
    bool goes_on(const char* action, const std::vector<SDL_Scancode>& runs, const char* picture) {
        const Queen it = queen();
        if (!began) {
            if (!plays(it, action)) return false;
            began = true, energy_before = energy(), x = here().x;
        }
        press(runs);
        thrown |= is_thrown();
        if (at % 5 == 0) save(std::string(picture) + "_" + std::to_string(1000 + at));
        return ++at > 3 && !plays(it, action);
    }
    float harm() const { return energy_before - energy(); }
    void tell() const { std::printf("  %u steps, %.0f harm, from %.0f to %.0f\n", at, double(harm()), double(x), double(here().x)); }
};
Strike strike;

// As the Spider Ball she goes up the far wall, to the ceiling if `ceiling`, and holds on there until the stamp.
bool shaken_off(uint32_t since, bool ceiling) {
    static bool there = false, held = false, lets_go = false;
    static uint32_t rolls_for = 0;
    const Queen it = queen();
    keeps_her_well();
    if (since == 0) there = held = lets_go = false, rolls_for = 0, strike = {}, script::call("Game.SetItemAmount", {"Samus", "ITEM_SPIDER_BALL", 1.0f}), stands_at(her(), 1300, 11330);
    if (!there) {
        press(since < 5 && !is_ball() ? std::vector{kBall} : since < 30 ? kNone : std::vector{kFreely, kRight});
        there = ball() && ball()->moves_as == BallWay::kHolds && (ceiling ? here().y > 12050 && here().x < 1200 - 2 * shifted() : here().y > 11500 + 5 * shifted());
        if (there) only(it, ceiling ? it.ai->m_shaking_jump_ceiling : it.ai->m_shaking_jump);
        return false;
    }
    const bool over = strike.goes_on("attackshakingjump", {kFreely}, ceiling ? "stamp_ceiling" : "stamp_wall");
    if (!strike.began) return false;
    const bool holds = ball() && ball()->moves_as == BallWay::kHolds;
    if (strike.at < 50) held = holds;
    if (held && !holds) ++rolls_for;
    lets_go |= held && !holds && here().y < 11260;
    if (!over) return false;
    std::printf("  held until %u steps, %.0f high now\n", strike.at - rolls_for, double(here().y));
    check(held && lets_go, ceiling ? "her stamp shakes the Spider Ball off the ceiling, though its button is held" : "her stamp shakes the Spider Ball off the wall, though its button is held");
    return true;
}

// She roars for three seconds.
struct Roar {
    bool blew = false;
    float left = 0, most = 0;                        // the farthest to the left since the wind blows, and how far to the right from there
    size_t caught = 0, away = 0;
};
Roar roar;
bool roars(uint32_t since, const std::vector<SDL_Scancode>& holds, const char* picture) {
    const Queen it = queen();
    if (since == 0) roar = {};
    const bool over = strike.goes(since, it.ai->m_roar, "attackroar", 700 + shifted(), g_game->m_wind ? holds : kNone, picture, 3);
    if (!strike.began) return false;
    if (!roar.blew) roar.left = here().x;
    roar.blew |= g_game->m_wind;
    if (g_game->m_wind) roar.left = std::min(roar.left, here().x), roar.most = std::max(roar.most, here().x - roar.left);
    roar.caught = std::max(roar.caught, it.ai->m_roar.m_caught.size());
    size_t away = 0;
    for (const CMissileMovement* const each : game_entities().m_scenario->m_missiles) away += plays(*each->entity) == "blownaway";
    roar.away = std::max(roar.away, away);
    if (!over) return false;
    strike.tell();
    std::printf("  carried %.0f, %zu missiles held at a time, %zu blown away\n", double(roar.most), roar.caught, roar.away);
    return true;
}

const Part kParts[] = {
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    {"she rests", 900, goes_back},
    {"she crushes", 900, [](uint32_t since) {
        const Queen it = queen();
        if (!strike.goes(since, it.ai->m_crushing, "attackcrushing", 560 + shifted(), kNone, "crush")) return false;
        strike.tell();
        check(strike.harm() == attack_damage("fDamageQueenCrushing") / 2 && strike.thrown && here().x > strike.x, "crushing hits who stands before her, and throws her to the right");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"and misses", 900, [](uint32_t since) {
        const Queen it = queen();
        if (!strike.goes(since, it.ai->m_crushing, "attackcrushing", 560 + shifted(), {kRight}, "crush_miss")) return false;
        strike.tell();
        check(strike.harm() == 0 && !strike.thrown, "who runs away as she begins isn't hit");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"she lunges", 900, [](uint32_t since) {
        const Queen it = queen();
        if (!strike.goes(since, it.ai->m_short_assault, "attackshortassault", 560 + shifted(), kNone, "lunge")) return false;
        strike.tell();
        check(strike.harm() == attack_damage("fDamageQueenShortAssault") / 2 && strike.thrown && here().x > strike.x + 300, "her lunge hits, and throws far");
        check(it.ai->m_ahead == 1 && it.at().x > it.ai->m_place.x + 650, "and she stands ahead");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"and misses too", 900, [](uint32_t since) {
        const Queen it = queen();
        if (!strike.goes(since, it.ai->m_short_assault, "attackshortassault", 560 + shifted(), {kRight}, "lunge_miss")) return false;
        strike.tell();
        check(strike.harm() == 0 && !strike.thrown, "who runs away as she begins isn't hit by it either");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"she stamps at a ball on the wall", 900, [](uint32_t since) { return shaken_off(since, false); }},
    {"she rests", 900, goes_back},
    {"she stamps at a ball under the ceiling", 900, [](uint32_t since) { return shaken_off(since, true); }},
    {"she rests", 900, goes_back},
    {"she roars at the ball", 900, [](uint32_t since) {
        if (!is_ball()) return check(false, "she is the ball"), true;
        if (!roars(since, {kLeft}, "roar_ball")) return false;
        check(roar.blew && roar.most > 300, "the roar takes the ball along, though it rolls against it");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"stands up", 200, [](uint32_t since) { return press(since % 20 < 5 ? std::vector{kUp} : kNone), !is_ball() && plays(her()) == "relax"; }},
    {"she stamps at a Spin Jump", 1200, [](uint32_t since) {
        static bool spins = false;
        static uint32_t ended = 0;
        const Queen it = queen();
        if (since == 0) strike = {}, spins = false, ended = 0, only(it, it.ai->m_shaking_jump), stands_at(her(), 700, 11330);
        keeps_her_well();
        // From side to side, and so that she is in the air as the ground shakes.
        const SDL_Scancode side = since / 60 % 2 ? kLeft : kRight;
        const bool jumps = strike.began ? strike.at >= 38 && strike.at < 60 : since % 30 < 22;
        const std::vector<SDL_Scancode> keys = jumps ? std::vector{side, kJumps} : std::vector{side};
        const bool over = strike.goes_on("attackshakingjump", keys, "stamp_spin");
        if (!strike.began) return press(keys), false;
        const bool now = action_has(her(), "Spin Jump");
        if (spins && !now && !ended && strike.at > 50) ended = strike.at, std::printf("  from her spin into %s at %u steps, %.0f high\n", plays(her()).c_str(), strike.at, double(here().y));
        if (ended == strike.at && ended) check(plays(her()) == "fall" && here().y > 11360, "her stamp ends a Spin Jump in the air");
        spins = now;
        if (!over) return false;
        check(ended && strike.harm() == 0, "and doesn't hurt");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"she roars", 900, [](uint32_t since) {
        if (!roars(since, kNone, "roar")) return false;
        check(roar.blew && std::fabs(here().x - kWall) < 3 && strike.harm() == 0, "the roar drives her who stands to the far wall, and doesn't hurt");
        check(!g_game->m_wind, "after it the wind is gone");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"she roars at someone who runs", 900, [](uint32_t since) {
        if (!roars(since, {kLeft}, "roar_run")) return false;
        check(roar.blew && roar.most > 100, "it takes along who runs against it");
        return true;
    }},
    {"she rests", 900, goes_back},
    {"she roars at missiles", 900, [](uint32_t since) {
        static float life = 0;
        const Queen it = queen();
        if (since == 0) life = it.life->life();
        std::vector<SDL_Scancode> keys{kFreely, kLeft, kMissiles};
        if (since / 60 % 2) keys.push_back(kUp);     // level, and slantwise
        if (since % 10 < 4) keys.push_back(kFires);
        if (!roars(since, keys, "roar_missiles")) return false;
        check(roar.caught > 0 && roar.away > 0 && it.ai->m_roar.m_caught.empty(), "the roar holds her missiles and blows them away");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(9000, 15);
}
