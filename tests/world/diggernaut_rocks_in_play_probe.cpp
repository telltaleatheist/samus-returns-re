// The Diggernaut's rocks, in the game itself. In the first stage they fall in one wave: Samus first stands under one and is hit, then she shoots the one over her down with missiles and stands in the gap that it leaves. In the second they fall in
// three, and a laser goes with them. While she shoots herself a gap it comes up with her, stays there, shows that it will burn, and burns her; then she goes away in time and it doesn't. The argument is as in `diggernaut_in_play`.
#include "diggernaut_in_play.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/world/ai_attack_component.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/fx_component.h"

namespace {

constexpr float kSecond = 30;                        // steps

const CAttack* attack_of(const Machine& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }
bool shows(const Machine& it, const char* name) {
    const HeldEffect* const its = dynamic_cast<CFXComponent*>(it.own->way(Way::kFX))->effect(StringId(name));
    return its && its->m_object.m_on;
}

std::vector<const CManicMinerBotRockMovement*> rocks() {
    std::vector<const CManicMinerBotRockMovement*> all;
    for (const CEntity* const each : game_entities().m_stepped.m_entities)
        if (each && each->on && !each->is_going)
            if (const auto* const rock = dynamic_cast<const CManicMinerBotRockMovement*>(each->way(Way::kMovement))) all.push_back(rock);
    std::ranges::sort(all, {}, [](const auto* each) { return each->entity->place.place().x; });
    return all;
}

// It touches her, or nearly so: they are some 170 wide to each side.
bool is_near(const Vector3& rock) { return std::fabs(rock.x - here().x) < 230 && std::fabs(rock.y - here().y) < 270; }
// Missiles at what is over her.
void shoots_up(uint32_t since) { press(since % 8 < 4 ? std::vector{kFreely, kUp, kMissiles, kFires} : std::vector{kFreely, kUp, kMissiles}); }

// What came of the rocks of one stage.
struct Fell {
    int32_t count = 0, to_floor = 0, away = 0;       // `away`: gone before they were at the floor
    std::set<int32_t> in_a_wave;
    float least_apart = 1e9f, slowest = 1e9f, fastest = 0;
    std::map<const CEntity*, Vector3> known;         // where each is; `look` has them where they are now
    bool one_was_near() const { return std::ranges::any_of(known, [](const auto& each) { return is_near(each.second); }); }

    void look() {
        std::map<const CEntity*, Vector3> now;
        int32_t begin = 0;
        const auto all = rocks();
        for (size_t i = 0; i < all.size(); ++i) {
            const Vector3 at = all[i]->entity->place.place();
            now[all[i]->entity] = at;
            if (const auto before = known.find(all[i]->entity); before == known.end()) {
                ++begin;
                for (const auto* const other : all)   // of its own wave
                    if (other != all[i] && !known.contains(other->entity)) least_apart = std::min(least_apart, std::fabs(other->entity->place.place().x - at.x));
            } else if (const float fell = before->second.y - at.y; fell > 0) {
                slowest = std::min(slowest, fell * kSecond), fastest = std::max(fastest, fell * kSecond);
            }
        }
        for (const auto& [each, at] : known)
            if (!now.contains(each)) ++(at.y < kGround + 60 ? to_floor : away);
        if (begin) in_a_wave.insert(begin), count += begin;
        known = now;
    }
};

// Until the next attack, on her feet and near enough that it has one to choose.
void waits(const Machine& it, uint32_t since) {
    keeps_her_well();
    if (is_ball() || begins(plays(her()), "crouch")) return press(since % 16 < 8 ? std::vector{kUp} : kNone);
    press(kNone);
    if (since % 100 == 0) stands_at(her(), it.at().x + 700, kGround);
}

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"its rocks", 14000, [](uint32_t since) {
        constexpr int32_t kEach = 2;
        static Fell fell;
        static int32_t often = 0, hits[2]{}, shot = 0;
        static bool was = false, placed = false;
        static const CEntity* meant = nullptr;
        static float had = 999, height = 0;
        const Machine it = machine();
        if (!it.ai->m_fights) return false;
        const bool now = attack_of(it) == &it.ai->m_rocks || !rocks().empty();
        const bool by_rock = fell.one_was_near(), shoots = often >= kEach;
        fell.look();
        if (!now && std::exchange(was, now)) {
            press(kNone), placed = false;
            if (++often == 2 * kEach) {
                const auto& its = *it.ai->m_rocks.m_its_own;
                std::printf("  %d rocks, %d to the floor and %d not, at least %.0f apart, up to %.0f a second; hit %d times under one, %d times in the gap; %d shot\n", fell.count, fell.to_floor, fell.away, double(fell.least_apart),
                            double(fell.fastest), hits[0], hits[1], shot);
                check(fell.in_a_wave == std::set{7} && its.m_waves == 1, "seven rocks fall at once, in one wave");
                check(std::fabs(fell.fastest - its.m_speed) < 5, "as fast as the settings say");
                check(fell.to_floor > fell.count / 2, "most come down to the floor and burst there");
                check(hits[0] == kEach, "one hits her when she stands under it");
                check(shot == kEach, "she can shoot one down with missiles");
                check(hits[1] == 0, "and isn't hit in the gap that it leaves");
                return true;
            }
        }
        was = now;
        if (!now) return waits(it, since), had = energy(), false;
        if (energy() < had) {
            hits[shoots] += by_rock;
            std::printf("    hit at %.0f %.0f by %.0f as it plays %s, she %s\n", double(here().x - it.at().x), double(here().y - kGround), double(had - energy()), plays(*it.own), plays(her()));
            save("rocks_hit_" + std::to_string(since));
        }
        keeps_her_well(), had = energy();
        if (since % 10 == 0) save(std::string("rocks_") + (shoots ? "shoots_" : "under_") + std::to_string(since));
        const auto all = rocks();
        if (!placed && all.size() == 7) {
            placed = true, meant = all[first_number + size_t(often % 2 ? 2 : 0)]->entity;
            stands_at(her(), meant->place.place().x, kGround);
        }
        const bool there = meant && std::ranges::any_of(all, [](const auto* each) { return each->entity == meant; });
        if (there) height = meant->place.place().y - here().y;
        else if (std::exchange(meant, nullptr) && shoots) shot += height > 270, std::printf("    the one that she shot at was gone %.0f above her\n", double(height));
        shoots && there ? shoots_up(since) : press(kNone);
        return false;
    }},
    {"it is stunned", 4000, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "rocks_stunned"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"and its laser", 14000, [](uint32_t since) {
        static Fell fell;
        static bool was = false, away = false;
        static int32_t often = 0, burned[2]{}, burns[2]{}, waves = 0, looked = 0;
        static uint32_t prepares_since = 0, burns_since = 0, began = 0;
        static std::vector<uint32_t> prepared, burnt;
        static float had = 999, stands = 0, off = 0;
        constexpr float kLane = 346;                 // so far from each other they fall, one of them where it stands
        const Machine it = machine();
        auto& its = it.ai->m_rocks_and_laser;
        const bool now = attack_of(it) == &its;
        const bool by_rock = fell.one_was_near();
        fell.look();
        if (!now && std::exchange(was, now)) {
            waves = std::max(waves, its.m_waves);
            std::printf("  %u: %d waves in %u steps, %s\n", since, its.m_waves, since - began, away ? "she went away" : "she stood");
            check(!shows(it, "laser00") && !shows(it, "lasertarget") && !shows(it, "innertarget"), "nothing is left of the laser after the attack");
            press(kNone);
            if (++often == 4) {
                std::printf("  %d rocks, %d to the floor, at least %.0f apart; burned %d of %d standing, %d of %d away; it aimed %.0f beside her at most\n", fell.count, fell.to_floor, double(fell.least_apart), burned[0], burns[0], burned[1], burns[1], double(off));
                const auto all_are = [](const std::vector<uint32_t>& steps, float seconds) { return !steps.empty() && std::ranges::all_of(steps, [&](uint32_t each) { return std::fabs(float(each) - seconds * kSecond) <= 2; }); };
                check(waves == its.m_its_own->m_waves && fell.in_a_wave == std::set{7}, "they fall in as many waves as the settings say, seven each");
                check(all_are(prepared, its.m_its_own->m_laser_prepares), "the laser shows for its time that it will burn");
                check(all_are(burnt, its.m_its_own->m_laser_hurts), "and burns for its time");
                check(burns[0] >= 2 && burned[0] == burns[0], "it burns her where she stands");
                check(burns[1] >= 2 && burned[1] == 0, "and doesn't when she goes away in time");
                check(off < 25, "it stays where it came up with her");
                check(looked > 60, "its head follows it");
                return true;
            }
        }
        if (now && !was) began = since, away = often % 2 == 1, prepares_since = burns_since = 0, stands = it.at().x + (often < 2 ? kLane : -kLane) * float(first_number == 3 ? 1 : 2);
        was = now;
        if (!now) return waits(it, since), had = energy(), false;
        if (its.m_prepares > 0 && !prepares_since) {
            prepares_since = since;
            off = std::max(off, std::hypot(its.m_aim.x - here().x, its.m_aim.y - here().y));
            std::printf("    %u: it aims at %.0f %.0f, she at %.0f %.0f\n", since, double(its.m_aim.x - it.at().x), double(its.m_aim.y - kGround), double(here().x - it.at().x), double(here().y - kGround));
        }
        if (its.m_burns > 0 && !burns_since) burns_since = since, prepared.push_back(since - prepares_since), ++burns[away], save("rocks_burns_" + std::to_string(since));
        if (its.m_burns <= 0 && burns_since) burnt.push_back(since - burns_since), burns_since = prepares_since = 0;
        const auto* const head = dynamic_cast<const CLookAtPosControl*>(animation_of(*it.own)->m_tree->control(StringId("head")));
        looked += head->m_control->m04 > 0.9f;
        if (energy() < had) {
            static uint32_t counted = ~0u;
            if (burns_since && counted != burns_since && !by_rock) counted = burns_since, ++burned[away];
            std::printf("    %u: hit at %.0f by %.0f, %s\n", since, double(here().x - it.at().x), double(had - energy()), burns_since ? "it burns" : "it doesn't burn");
        }
        keeps_her_well(), had = energy();
        if ((since - began) % 15 == 0) save(std::string("rocks_laser_") + (away ? "away_" : "") + std::to_string(since));
        // She shoots the rocks in her lane. Away is where it doesn't burn, from half a second before.
        const bool goes = away && ((its.m_prepares > 0 && its.m_prepares < 0.5f) || its.m_burns > 0);
        shoots_up(since);
        if (since == began || goes || (its.m_burns <= 0 && std::fabs(here().x - stands) > 20 && !is_ignored())) stands_at(her(), goes ? stands + (std::fabs(stands - it.at().x) > 1.5f * kLane ? -1.0f : 1.0f) * std::copysign(kLane, stands - it.at().x) : stands, kGround);
        return false;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 36000;
const int kChecks = 25;

}  // namespace
