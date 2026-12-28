// The game itself, without a window: a swarm of parabites in Area 2. All fifty are seen, fly about their home, and die one by one of her beam, some at once of the Plasma Beam, of an electric blow and of a missile; a plain blow goes through
// them; a group hurts who touches it, and her Lightning Armor kills those that it meets; what dies leaves something behind now and then; and with the last one the swarm is gone. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/tunables/ability_tunables.h"
#include "game/world/attack_component.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/swarm_controller.h"
#include "game/world/ability_component.h"
#include "game/world/energy_shield.h"
#include "game/world/gun_component.h"
#include "game/world/special_energy_component.h"
#include "platform/system/close_request.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void go_to(const char* level, const char* start) { g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String("")); }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
void tap(const char* control, uint32_t since, uint32_t from) {
    if (since == from || since == from + 4) press(control, since == from);
}

constexpr float kGun = 130;                          // over her feet
constexpr uint32_t kShoots = 900;
constexpr Vector3 kAway{5600, -1373, 0};      // on the floor below them, to the left

CEntity* swarm() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->on && !one->is_going && one->actor_class && one->actor_class->name == StringId("parabite")) return one;
    return nullptr;
}
CSwarmControllerComponent& leader() { return *swarm_controller_of(*swarm()); }
int left() {
    int all = 0;
    if (swarm())
        for (const auto& each : leader().m_groups) all += each.m_left;
    return all;
}
int shown() {
    int all = 0;
    for (const auto& group : leader().m_billboards->m_groups)
        for (const PooledPicture* const each : group.m_pictures) all += each->is_shown();
    return all;
}
int fallen() {
    return int(std::ranges::count_if(game_entities().m_stepped.m_entities, [](const CEntity* one) { return one->on && !one->is_going && one->actor_class && std::string(one->actor_class->name.c_str()).starts_with("item_"); }));
}
// The one that is farthest to the left, of those at a height that she reaches from the ground.
Vector3 first_one() {
    Vector3 found{1e6f, 0, 0};
    for (const auto& group : leader().m_billboards->m_groups)
        for (const PooledPicture* const each : group.m_pictures)
            if (const Vector3 its = each->place_now(); each->is_shown() && its.x < found.x) found = its;
    return found;
}
// The others of the room are put away: they would push her about.
void alone() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one != swarm() && one->on && !one->is_going && one->way(Way::kAI) && one != &who() && std::hypot(one->place.place().x - at().x, one->place.place().y - at().y) < 3000) game_entities().delete_later(*one);
}
void stay(const Vector3& to) { life().m_life = 99, who().put_at({to.x, std::max(to.y, kAway.y), 0}), who().place.take_angles({0, 1.5707964f, 0}); }

void has_plasma(bool on) {
    static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_PLASMA_BEAM"), on);
    Blackboard none;
    static_cast<CGunComponent*>(who().way(Way::kGun))->player_is_reset(none);   // it looks what she has
}

const CFlockingSwarmControllerComponent& flock() { return dynamic_cast<const CFlockingSwarmControllerComponent&>(leader()); }
// Until they are back from where a hit has sent them she stands aside, and she is over what happened to her before.
bool rests(uint32_t& since) {
    static uint32_t began = 0;
    if (!since) began = 0;
    if (!began) {
        stay({kAway.x - 500, kAway.y, 0}), life().m_not_hurt_for = 0;
        if (since < 40 || flock().m_goes != CFlockingSwarmControllerComponent::Goes::kIdle) return true;
        began = since;
    }
    since -= began;
    return false;
}

// How they go for her: she keeps her life, so that she sees all of it.
struct Came {
    float nearest = 1e6f, lost = 0;
    void look() {
        lost += 99 - life().m_life, life().m_life = 99;
        nearest = std::min(nearest, std::hypot(flock().m_target.x - at().x, flock().m_target.y - at().y));
    }
} came;

bool she_strikes(uint32_t since, bool electric) {
    if (rests(since)) return false;
    static int before = 0;
    static float had = 0, paid = 0;
    CAbilityComponent& abilities = *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY")));
    if (!since) {
        script::call("Game.SetItemAmount", {"Samus", "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", 1.0f});
        abilities.unlock_ability("EnergyShield", true), abilities.choose_any();
        electric ? lightning_armor_of_player()->turn_on() : lightning_armor_of_player()->turn_off(true);
        aeion_of(who())->fill(), before = left(), had = aeion_of(who())->amount(), paid = 0;
    }
    // Of one step: those that fly against her armor meanwhile cost their own price, and what they leave gives some back.
    const auto& prices = CTunableAbilityEnergyShield::s_tunable;
    const float of_touch = prices.default_impact_consumption * prices.parabite_default, of_blow = prices.default_impact_consumption * prices.melee_parabite_default;
    const float cost = had - aeion_of(who())->amount();
    if (cost > 0 && std::abs(std::fmod(cost, of_touch) - of_blow) < 0.01f) paid = of_blow;
    had = aeion_of(who())->amount();
    if (const Vector3 its = first_one(); since < 20) stay({its.x - 130, its.y - kGun, 0}), life().m_not_hurt_for = 0.5f;
    tap("x", since, 5);
    if (since == 12 || since == 16) save((electric ? "electric" : "plain") + std::to_string(since));
    if (since < 60) return false;
    std::printf("  %d of them, for %.0f Aeion\n", before - left(), double(paid));
    if (electric) check(left() < before && paid > 0, "an electric blow takes some of them, for the Aeion that they cost");
    else check(left() == before, "a plain blow goes through them");
    lightning_armor_of_player()->turn_off(true);
    return true;
}

// The middle of the group with the most left that is over the ground, and how many those are.
Vector3 middle_of_most(int* count) {
    Vector3 found{0, 0, 0};
    *count = 0;
    for (const auto& group : leader().m_billboards->m_groups)
        if (const int its = leader().left_in(group.m_index); group.m_shown && group.moved_place().y > kAway.y + 60 && its > *count) found = group.moved_place(), *count = its;
    return found;
}

// She is put amid them. With the armor on they die of it, for Aeion; without it they hurt her, by how many there are.
bool she_touches(uint32_t since, bool armor) {
    if (rests(since)) return false;
    static int before = 0, most = 0, hurt_at = -1;
    static std::vector<int> lived;
    static float had = 0, lost = 0, paid = 0;
    Vector3 its;
    if (!since) {
        armor ? lightning_armor_of_player()->turn_on() : lightning_armor_of_player()->turn_off(true);
        aeion_of(who())->fill(), before = left(), had = life().m_life, lost = 0, hurt_at = -1, lived.clear();
        for (const auto& each : leader().m_groups) lived.push_back(each.m_left);
    }
    if (hurt_at < 0 && (life().m_life < had || left() < before)) hurt_at = int(since), lost = had - life().m_life, paid = 1000 - aeion_of(who())->amount();
    if (hurt_at < 0) its = middle_of_most(&most), stay({its.x, its.y - 90, 0});
    if (hurt_at >= 0 && since == uint32_t(hurt_at) + 4) save(armor ? "armor" : "harm");
    if (since < 40) return false;
    const auto& prices = CTunableAbilityEnergyShield::s_tunable;
    const float of_one = attack_damage("fDamageParabiteDefault");
    std::printf("  amid a group of %d at step %d: %.1f lost at first, %d of them gone, %.0f Aeion\n", most, hurt_at, double(lost), before - left(), double(paid));
    if (armor) check(lost == 0 && life().m_life == had && left() < before && paid > 0 && std::fmod(paid + 0.01f, prices.default_impact_consumption * prices.parabite_default) < 0.02f, "her Lightning Armor keeps them off for Aeion, and those near die of it");
    else check(left() == before && std::ranges::any_of(lived, [of_one](int count) { return count > 1 && lost == of_one * float(count); }), "a group hurts who touches it, as often as it has creatures left");
    lightning_armor_of_player()->turn_off(true);
    life().m_life = 99;
    return true;
}

const std::vector<Part> kParts = {
    {"Area 2", 900, [](uint32_t since) {
        if (!since) go_to("s028_area2c", "StartPoint0");
        if (since < 60 || !is_in("s028_area2c")) return false;
        if (since < 90) push(1, 0);
        return since > 130;
    }},
    {"the swarm", 300, [](uint32_t since) {
        static std::vector<Vector3> were;
        static std::vector<float> flown;
        static float farthest = 0;
        static Vector3 target_was;
        static float target_went = 0;
        if (!since) put(kAway);
        if (since < 60 || !swarm()) return false;
        alone();
        const auto& flock = dynamic_cast<const CFlockingSwarmControllerComponent&>(leader());
        std::vector<Vector3> are;
        for (const auto& group : flock.m_billboards->m_groups) are.push_back(group.place());
        if (since == 60) were = are, flown.assign(are.size(), 0), target_was = flock.m_target;
        for (size_t i = 0; i < are.size(); ++i) {
            flown[i] += std::hypot(are[i].x - were[i].x, are[i].y - were[i].y);
            farthest = std::max(farthest, std::hypot(are[i].x - flock.m_target.x, are[i].y - flock.m_target.y));
        }
        target_went += std::hypot(flock.m_target.x - target_was.x, flock.m_target.y - target_was.y);
        were = are, target_was = flock.m_target;
        if (since >= 100 && since % 5 == 0) save("flock" + std::to_string(since));
        if (since < 180) return false;
        const auto& own = dynamic_cast<const CCharClassFlockingSwarmControllerComponent&>(*flock.settings);
        std::printf("  in 120 steps the groups flew %.0f to %.0f, up to %.0f from the target, which went %.0f\n", double(std::ranges::min(flown)), double(std::ranges::max(flown)), double(farthest), double(target_went));
        save("swarm");
        check(leader().m_groups.size() == 10 && left() == 50 && shown() == 50, "a swarm has ten groups of five, and all are seen");
        const float far = own.m_speed * 120 / 30;    // when nothing turns them
        check(std::ranges::all_of(flown, [far](float its) { return its > far * 0.9f && its < far * 1.01f; }) && farthest < own.m_reach * 1.5f, "they fly all the time, and stay together near where they are at home");
        return true;
    }},
    {"her beam", 200, [](uint32_t since) {
        const Vector3 its = first_one();
        static int before = 0, least = 0;
        if (!since) before = least = left();
        if (since < 14) stay({its.x - 260, its.y - kGun, 0});
        tap("y", since, 5);
        if (left() < least) std::printf("  %u: %d left\n", since, left()), least = left();
        static int hit = -1;
        if (hit < 0 && left() < before) hit = int(since);
        if (since >= 14) came.look();
        if (hit >= 0 && (since - uint32_t(hit)) % 6 == 0) save("comes" + std::to_string(since - uint32_t(hit)));
        if (hit >= 0 && since <= uint32_t(hit) + 12 && (since - uint32_t(hit)) % 4 == 0) save("beam" + std::to_string(since - uint32_t(hit)));
        if (since < 60) return false;
        check(left() == before - 1 && shown() == left(), "a shot of her beam takes one of them");
        return true;
    }},
    {"they come", 600, [](uint32_t since) {          // she stays where she has shot from
        static uint32_t back = 0;
        const bool goes = flock().m_goes == CFlockingSwarmControllerComponent::Goes::kAttack;
        came.look();
        if (!since) check(goes && flock().m_attack_along == flock().m_attacks[1].m_path, "the hit has sent them along the path on her side");
        if (!back && !goes) back = since;
        if (!back || since < back + 20) return false;
        std::printf("  they came as near as %.0f, took %.0f, and were back %u steps later\n", double(came.nearest), double(came.lost), back);
        check(came.nearest < 200 && came.lost > 0, "they fly over her and hurt her");
        check(flock().m_goes == CFlockingSwarmControllerComponent::Goes::kIdle, "and go back to rest");
        return true;
    }},
    {"the Plasma Beam", 900, [](uint32_t since) {
        if (rests(since)) return false;
        static int before = 0;
        static std::vector<int> lived;
        if (!since) {
            has_plasma(true), before = left();
            for (const auto& each : leader().m_groups) lived.push_back(each.m_left);
        }
        if (const Vector3 its = first_one(); since < 30) stay({its.x - 260, its.y - kGun, 0});
        tap("y", since, 20);
        if (since == 24) save("plasma");
        if (since < 70) return false;
        std::printf("  the Plasma Beam took %d\n", before - left());
        check(before - left() > 3, "the three shots of the Plasma Beam go on through the groups");
        check(std::ranges::equal(leader().m_groups, lived, [](const auto& now, int then) { return then - now.m_left <= 3; }), "and each takes one at most of each that it meets");
        has_plasma(false);
        return true;
    }},
    {"a plain blow", 900, [](uint32_t since) { return she_strikes(since, false); }},
    {"their harm", 900, [](uint32_t since) { return she_touches(since, false); }},
    {"her armor", 900, [](uint32_t since) { return she_touches(since, true); }},
    {"an electric one", 900, [](uint32_t since) { return she_strikes(since, true); }},
    {"a missile", 900, [](uint32_t since) {
        if (rests(since)) return false;
        static int before = 0, hit = -1;
        if (!since) {
            for (const char* const item : {"ITEM_WEAPON_MISSILE_MAX", "ITEM_WEAPON_MISSILE_CURRENT"}) script::call("Game.SetItemAmount", {"Samus", item, 10.0f});
            before = left();
        }
        if (const Vector3 its = first_one(); hit < 0) stay({its.x - 200, its.y - kGun, 0});
        if (!since) press("r", true);
        if (hit < 0) tap("y", since % 24, 7);        // they fly on, so not each one meets them
        if (hit < 0 && left() < before) hit = int(since);
        if (hit >= 0 && since == uint32_t(hit) + 4) save("missile");
        if (since < 180 && (hit < 0 || since < uint32_t(hit) + 20)) return false;
        press("r", false), press("y", false);
        std::printf("  a missile took %d\n", before - left());
        check(left() < before, "a missile takes those around where it hits");
        return true;
    }},
    {"all of them", 2400, [](uint32_t since) {
        static uint32_t gone = 0;
        static int most = 0;
        most = std::max(most, fallen());
        if (swarm() && left()) {
            const Vector3 its = first_one();
            if (since < kShoots) {                   // she may stand or fall, so a little higher and lower
                stay({its.x - 200, its.y - kGun + 25 * (float(since / 12 % 5) - 2), 0});
                tap("y", since % 12, 5);
                return false;
            }
            if (since == kShoots) std::printf("  %d are left for her blow\n", left()), press("y", false), save("few"), lightning_armor_of_player()->turn_on();
            if ((since - kShoots) % 60 < 20) stay({its.x - 100, its.y - kGun, 0}), aeion_of(who())->fill();
            tap("x", (since - kShoots) % 60, 5);
            return false;
        }
        if (!gone) gone = since, press("x", false), std::printf("  the last after %u steps, %d things lay there at most\n", since, most);
        if (since == gone + 5) save("last");
        if (since < gone + 60) return false;
        check(!swarm(), "with its last one the swarm is gone");
        check(most > 0, "and some left a thing to take");
        return true;
    }},
};

void each_step() { if (wrong && !std::getenv("MSR_TRACE")) request_close(); }
const std::vector<Part>& parts() { return kParts; }
}  // namespace

int main() { return play("parabites-in-play", 7000, 16); }
