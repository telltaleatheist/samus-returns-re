// The Diggernaut attacks with its lasers, in the game itself. In each of the first two stages Samus first stands where they hit her, and shoots missiles at its head as they turn; then she is kept between them as they go round, at sixteen units a
// step at most, and they miss her. In the last stage eight at once go through the room: she stands in their way, and then she is kept at the heights where there is room between them. The argument is as in `diggernaut_in_play`.
#include "diggernaut_in_play.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

#include "game/graphics/held_effect.h"
#include "game/world/ai_attack_component.h"
#include "game/world/fx_component.h"

namespace {

constexpr float kPi = std::numbers::pi_v<float>, kHerMiddle = 20, kStands = 27, kStride = 16;   // her place is that far over her middle, and over the floor's as it was asked for; and how far she is moved in a step at most

const CAttack* attack_of(const Machine& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }

EffectObject* effect(const CEntity& own, const std::string& name) {
    HeldEffect* const its = dynamic_cast<CFXComponent*>(own.way(Way::kFX))->effect(StringId(name.c_str()));
    return its ? &its->m_object : nullptr;
}
std::string numbered(const char* name, int which) { return std::string(name) + "0" + std::to_string(which); }

// Where one of them points: that which burns, or that which shows where it will. NaN: neither.
float points_to(const Machine& it, int which) {
    EffectObject *const beam = effect(*it.own, numbered("particleLaser", which)), *const line = effect(*it.own, numbered("laser", which));
    if (beam->m_on) return beam->m_place.angles().z - kPi / 2;
    return line->m_on ? line->m_place.angles().z : NAN;
}
float within(float angle) { return std::remainder(angle, 2 * kPi); }

// What came of the attacks of one kind.
struct Came {
    int32_t often = 0, whole = 0, hit = 0, reached = 0, shots = 0, meant = 0;
    std::set<int32_t> times;                         // by its own count
    float least = 1e9f, most = 0;                    // how far they turned
    float knocked = 0;                               // how far, by a hit
};

bool lands(const Machine& it, const std::string& impact) {   // on the floor, a wall or the ceiling of its room
    EffectObject* const its = effect(*it.own, impact);
    if (!its->m_on) return false;
    const Vector3 at = its->m_place.place();
    const auto near = [](float one, float other) { return std::fabs(one - other) < 40; };
    return near(at.y, kGround - 100) || near(at.y, kGround) || near(at.y, kGround + 1100) || std::fabs(at.x - it.at().x) > 900;
}

// Until the next attack, on her feet and near enough that it has one to choose.
void waits(const Machine& it, uint32_t since) {
    keeps_her_well();
    if (is_ball() || begins(plays(her()), "crouch")) return press(since % 16 < 8 ? std::vector{kUp} : kNone);
    press(kNone);
    if (since % 100 == 0) stands_at(her(), it.at().x + 700, kGround);
}

// Of a turning laser. True once two came while she stood there and two while she kept away.
bool turns(uint32_t since, CManicMinerBotRotatingLaserAttack& laser, int beams, Came (&came)[2]) {
    constexpr int32_t kEach = 2;
    static bool was = false, away = false, hit = false, placed = false;
    static float angle = NAN, turned = 0, had = 999, head = 0;
    static int32_t done = 0;
    static uint32_t begun = 0;
    static Vector3 last{};
    static float hit_at = NAN;
    const Machine it = machine();
    if (since == 0) was = away = hit = false;
    const bool now = attack_of(it) == &laser;
    if (now && !was) away = came[0].often >= kEach, ++came[away].often, angle = NAN, turned = 0, hit = false, begun = since, hit_at = NAN, placed = false;
    Came& its = came[away];
    if (!now && was) {
        ++its.whole, its.times.insert(done), its.least = std::min(its.least, turned), its.most = std::max(its.most, turned);
        std::printf("  %u: it went round %d times, %.2f turns, %s, in %u steps\n", since, done, double(turned / (2 * kPi)), hit ? "and hit her" : "and missed her", since - begun);
        was = false;
        press(kNone);
        return came[1].often >= kEach;
    }
    was = now;
    if (!now) {
        waits(it, since), had = energy();
        return false;
    }
    done = laser.m_done;
    const bool burns = laser_turns(it);
    const float to = points_to(it, 0);
    if (burns && !std::isnan(angle)) turned += std::fabs(within(to - angle));
    angle = burns ? to : NAN;
    if (burns) {
        int32_t reach = 0;
        for (int i = 0; i < beams; ++i) reach += lands(it, numbered("Impact", i));
        its.meant += beams, its.reached += reach;
    }
    if (energy() < had) {
        hit = true, ++its.hit;
        hit_at = here().x;
        std::printf("    hit at %.0f %.0f by %.0f as it plays %s, she %s\n", double(here().x - it.at().x), double(here().y - kGround), double(had - energy()), plays(*it.own), plays(her()));
    }
    if (since % 40 == 0) save("lasers_" + std::string(laser.name().c_str()) + (away ? "_away_" : "_") + std::to_string(since));
    keeps_her_well(), had = energy();
    if (away) {
        if (std::isnan(to) || (!burns && turned > 0)) return stands_at(her(), it.at().x + 700, kGround), false;
        const float between = to + (beams == 2 ? kPi / 2 : kPi / 3), far = 520;
        const Vector3 eye = effect(*it.own, "laser00")->m_on ? effect(*it.own, "laser00")->m_place.place() : effect(*it.own, "particleLaser00")->m_place.place();
        const Vector3 next{eye.x + std::cos(between) * far, std::max(eye.y + std::sin(between) * far + kHerMiddle, kGround + kStands), 0};
        // Until they burn the first may still point where the rocks' laser did.
        const Vector3 from = std::exchange(placed, burns > 0) ? last : next;
        const float left = std::hypot(next.x - from.x, next.y - from.y), share = left > kStride ? kStride / left : 1;
        last = {from.x + (next.x - from.x) * share, from.y + (next.y - from.y) * share, 0};
        her().put_at({last.x, last.y, her().place.place().z});
        return false;
    }
    if (is_ball()) return press(since % 16 < 8 ? std::vector{kUp} : kNone), false;
    const uint32_t step = (since - begun) % 90;
    if (step == 0) head = it.ai->m_head_life = 2000;
    if (it.ai->m_head_life < head) ++its.shots, head = it.ai->m_head_life;
    if (!std::isnan(hit_at)) its.knocked = std::max(its.knocked, std::fabs(here().x - hit_at));
    if (step == 0) stands_at(her(), it.at().x + 380 + 7 * float(first_number), kGround), hit_at = NAN;
    std::vector<SDL_Scancode> keys{kFreely, kLeft, kUp, kMissiles};
    if (step == 41) keys.push_back(kFires);
    press(step < 3 ? kNone : keys);
    return false;
}

void turned_right(const CManicMinerBotRotatingLaserAttack& laser, int beams, const Came (&came)[2]) {
    const int32_t times = laser.m_its_own->m_times;
    std::printf("  %d and %d came; %d of %d ends on the walls; hit %d times standing and %d keeping away, knocked %.0f by it; %d missiles hit its head\n", came[0].whole, came[1].whole,
                came[0].reached + came[1].reached, came[0].meant + came[1].meant, came[0].hit, came[1].hit, double(came[0].knocked), came[0].shots);
    check(came[0].times == std::set{times} && came[1].times == std::set{times}, "each time it goes round as often as its settings say");
    check(std::min(came[0].least, came[1].least) > (float(times) - 0.1f) * 2 * kPi && std::max(came[0].most, came[1].most) < (float(times) + 0.1f) * 2 * kPi, "and so do the lasers that are seen");
    check(came[0].meant > 0 && came[0].reached + came[1].reached == came[0].meant + came[1].meant, std::to_string(beams) + " of them, each up to the floor, a wall or the ceiling");
    check(came[0].hit >= 2 && came[0].knocked < 300, "they hit her where she stands, and only knock her a little aside");
    check(came[0].shots >= 2, "her missiles wear its head meanwhile");
    check(came[1].hit == 0, "between them she isn't hit");
}

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"the first stage", 9000, [](uint32_t since) {
        static Came came[2];
        const Machine it = machine();
        if (!it.ai->m_fights || !turns(since, it.ai->m_turning_laser_1, 2, came)) return false;
        turned_right(it.ai->m_turning_laser_1, 2, came);
        return true;
    }},
    {"it is stunned", 4000, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "lasers_stunned"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"the second stage", 9000, [](uint32_t since) {
        static Came came[2];
        const Machine it = machine();
        if (!turns(since, it.ai->m_turning_laser_2, 3, came)) return false;
        turned_right(it.ai->m_turning_laser_2, 3, came);
        return true;
    }},
    {"in the second stage", 4000, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "lasers_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"the last stage", 9000, [](uint32_t since) {
        constexpr int32_t kEach = 2;
        static bool was = false, hit = false, both = false;
        static int32_t often[2]{}, hits_in[2]{};
        static uint32_t shown = 0, burnt = 0, seen_first = 0, burns_since = 0;
        static float had = 999, least = 1e9f, most = -1e9f;
        const Machine it = machine();
        CManicMinerBotMultiplePiercingLaserAttack& lasers = it.ai->m_piercing_lasers;
        const bool now = attack_of(it) == &lasers, away = was ? often[0] + often[1] > kEach : often[0] >= kEach;
        if (now && !was) ++often[away], hit = false, seen_first = burns_since = 0;
        if (!now && was) {
            hits_in[away] += hit;
            std::printf("  %u: eight, %s; seen %u steps before they burn\n", since, hit ? "which hit her" : "which missed her", burns_since - seen_first);
            both = !lasers.m_laser.get();
        }
        was = now;
        if (!now) {
            waits(it, since), had = energy();
            if (often[1] < kEach) return false;
            std::printf("  %d and %d came, and hit her in %d and %d; from %.0f to %.0f of the machine\n", often[0], often[1], hits_in[0], hits_in[1], double(least), double(most));
            check(shown > 0 && burnt > 0, "it is shown where the eight will be before they burn, and all eight are seen then");
            check(least < -900 && most > 900, "they go through the room from wall to wall");
            check(hits_in[0] == kEach, "and hit her where she stands");
            check(hits_in[1] == 0, "at the heights between them she isn't hit");
            check(both, "the lasers are gone after the attack");
            return true;
        }
        const CEntity* const laser = lasers.m_laser.get();
        int32_t points = 0, burn = 0;
        for (int i = 0; laser && i < 8; ++i) {
            EffectObject* const its = effect(*laser, numbered("laser", i));
            points += effect(*laser, numbered("pointer", i))->m_on, burn += its->m_on;
            if (lasers.m_burns && its->m_on) least = std::min(least, its->m_place.place().x - it.at().x), most = std::max(most, its->m_place.place().x - it.at().x);
        }
        if (points == 8 && !lasers.m_burns && !seen_first) seen_first = since, ++shown;
        if (lasers.m_burns && !burns_since) burns_since = since;
        burnt += lasers.m_burns && burn == 8;
        if (energy() < had) {
            hit = true;
            std::printf("    hit at %.0f %.0f by %.0f, %u steps after they began to burn\n", double(here().x - it.at().x), double(here().y - kGround), double(had - energy()), since - burns_since);
        }
        if (since % 40 == 0) save(std::string("lasers_eight") + (away ? "_away_" : "_") + std::to_string(since));
        keeps_her_well(), had = energy();
        const uint32_t for_now = burns_since ? since - burns_since : 0;
        // They come in from the walls, the lowest first, go out again with room between the second and the third, and come in once more with room under the highest.
        const float high = for_now < 100 ? 830.0f : for_now < 205 ? 510 : 710;
        static float at = 0;
        at = away ? at + std::clamp(high - at, -kStride, kStride) : 0;
        if (away) her().put_at({it.at().x + (first_left() ? 600.0f : -600.0f), kGround + at, her().place.place().z});
        else stands_at(her(), it.at().x + (first_left() ? 600.0f : -600.0f), kGround);
        return false;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 33000;
const int kChecks = 29;

}  // namespace
