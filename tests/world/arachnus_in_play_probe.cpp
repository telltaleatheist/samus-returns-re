// The game itself, without a window, with Arachnus in Area 2: Samus shoots her way in, he wakes and gets on his feet; his wave hurts her, he rolls up and rams, gets up, and stomps with a wave that hurts her. The
// fight goes on by itself for rounds more, with his jumps as a ball; his fire hurts her, and a bomb of hers puts the ball on his feet. She loses to him and fights again, also from a save made before; she wins by
// her shots, takes the Spring Ball, and gets out by the level's own way. All he does he does by himself. All she does is done with the keys, but that she is put near him or far from him, gets weapons and energy,
// and that his life is cut short.
#include <cmath>
#include <set>

#include "by_keys.h"
#include "new_item_page.h"

#include "game/camera/animated_camera.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/drawer.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_objects.h"
#include "game/menus/ingame_menu.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_ball.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/nav_mesh.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace {

constexpr float kGround = 4727;                      // the arena is from -3000 to -1000, and he sleeps at -2750

struct Ball {
    CEntity* own = nullptr;
    CArachnusBallAIComponent* ai = nullptr;
    CArachnusBallMovement* moves = nullptr;
    explicit operator bool() const { return ai && moves; }
    float x() const { return own->place.place().x; }
};

Ball ball() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<CArachnusBallAIComponent*>(one->way(Way::kAI))) return {one, ai, dynamic_cast<CArachnusBallMovement*>(one->way(Way::kMovement))};
    return {};
}

std::string plays(const CEntity* who) {
    const auto* const its = who ? animation_of(*who) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

void in_the_middle() { stands_at(her(), -2400, kGround); }

struct Feet {
    CEntity* own = nullptr;
    CArachnusAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    float x() const { return own->place.place().x; }
    float side() const { return own->place.angles().y > 0 ? 1.0f : -1.0f; }
};
Feet feet() {
    CEntity* const its = ball() ? ball().ai->other() : nullptr;
    return its ? Feet{its, dynamic_cast<CArachnusAIComponent*>(its->way(Way::kAI)), life_of(*its)} : Feet{};
}

const char *const kEntrance = "Door004", *const kExit = "Door014", *const kSpringBall = "LE_PowerUp_Springball";
CDoorLifeComponent::State state_of(const char* door) { return dynamic_cast<const CDoorLifeComponent&>(*life_of(*thing(door))).state(); }
bool is_shut(const char* door) { return state_of(door) != CDoorLifeComponent::State::kOpen; }
bool is_locked(const char* door) { return state_of(door) == CDoorLifeComponent::State::kLocked; }
std::string area() { return g_sub_areas->now() ? g_sub_areas->now()->m_area->m_name.c_str() : ""; }
CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
bool has(const char* item) { return static_cast<const CInventoryComponent*>(her().way(Way::kInventory))->amount(StringId(item)) > 0; }
int32_t deaths() {
    int32_t all = 0;
    g_game->m_board.get(section_of_level(), StringId("entity_SG_Arachnus_001_deaths"), &all);
    return all;
}
const std::vector<SDL_Scancode> kNone;
std::vector<SDL_Scancode> pulse(uint32_t since, std::vector<SDL_Scancode> held, SDL_Scancode key, uint32_t every = 8) {
    if (since % every < every / 2) held.push_back(key);
    return held;
}
void has_bombs() {
    for (const char* const item : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB"}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
}
void press_key(SDL_Scancode key, bool& is_down, bool down) {
    if (std::exchange(is_down, down) == down) return;
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
// The keys that close a message, and the page after it.
void says_yes(bool down) {
    static bool is_down = false;
    press_key(SDL_SCANCODE_L, is_down, down);
}
void goes_back(bool down) {
    static bool is_down = false;
    press_key(SDL_SCANCODE_K, is_down, down);
}
void has_full_energy() { life_of(her())->m_most = 599, life_of(her())->set_life(599, false); }
void looks_at(float x) { her().face({0, x < here().x ? -1.5707964f : 1.5707964f, 0}); }

// Through the door, whose shield a missile breaks and which a shot opens, until she stands in his room and it is shut.
bool walks_in(uint32_t since) {
    if (since == 0) stands_at(her(), -550, 5000), script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_MISSILE_MAX", 10.0f}), script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_MISSILE_CURRENT", 10.0f});
    has_full_energy();
    if (since < 30) return press(kNone), false;
    const bool is_in = here().x < -1150, is_covered = dynamic_cast<const CDoorLifeComponent&>(*life_of(*thing(kEntrance))).m_shield.get();
    press(is_in ? kNone : !is_shut(kEntrance) || here().x < -900 || since < 40 ? std::vector{kLeft} : pulse(since, is_covered ? std::vector{kMissiles} : kNone, kFires));
    return is_in && is_shut(kEntrance);
}

// To him, until he wakes, and is on his feet once the intro is over.
bool wakes_him(uint32_t since) {
    has_full_energy();
    const Ball it = ball();
    if (since == 0) in_the_middle();
    press(since > 60 && !it.ai->m_is_awake ? std::vector{kLeft} : kNone);
    if (!it.ai->m_is_awake) return false;
    if (std::fabs(here().x + 2400) > 100) in_the_middle();
    return it.ai->m_fights && it.ai->other()->on && plays(it.ai->other()) != "intro";
}

// What he sent off that is still there: a wave or a ball of fire.
const CEntity* sent(const char* actor) {
    for (const CEntity* const each : game_entities().m_stepped.m_entities)
        if (each && !each->is_going && each->actor_class && each->actor_class->name == StringId(actor)) return each;
    return nullptr;
}

// Rolled up beside him she lays bombs.
void lays_bombs(uint32_t since) {
    if (!is_ball()) return press(since < 6 || (since > 40 && since % 16 < 8) ? std::vector{kDown} : kNone);
    const Ball it = ball();
    if (since % 12 == 0) stands_at(her(), std::clamp(it.x() + 100 * (it.own->place.angles().y > 0 ? 1.0f : -1.0f), -2930.0f, -1070.0f), kGround);
    press(pulse(since, kNone, kFires, 6));
}

// Far enough from him that he can do it where he stands, she waits until that attack hurts her.
bool is_hurt_by(uint32_t since, const char* actor, const char* action, const std::string& what) {
    static bool did = false;
    static float farthest = 0;
    static uint32_t last = 0;
    if (since == 0) did = false, farthest = 0, last = 0;
    const Feet it = feet();
    if (!it.own->on) return has_full_energy(), press(is_ball() ? pulse(since, kNone, kUp, 10) : kNone), false;   // until he gets up
    if (is_ball()) return has_full_energy(), press(pulse(since, kNone, kUp, 10)), false;
    press(kNone);
    const CEntity* const shot = sent(actor);
    did |= plays(it.own).starts_with(action);
    if (shot) last = since, farthest = std::max(farthest, std::fabs(shot->place.place().x - it.x()));
    if (energy() < 599 && last && since - last < 3 &&   // what hits her is gone in the same step
        std::fabs(here().x - it.x()) > 400) {
        std::printf("  after %u steps, %.0f from him, she has %.0f left; it came %.0f far\n", since, double(std::fabs(here().x - it.x())), double(energy()), double(farthest));
        return check(did && farthest > 200, what), true;
    }
    has_full_energy();
    if (!shot) stands_at(her(), std::clamp(it.x() < -2000 ? it.x() + 1000 : it.x() - 1000, -2930.0f, -1070.0f), kGround);
    return false;
}

// He does that by himself. Whether he is the ball.
bool rolls_up(uint32_t since) {
    static bool did = false;
    has_full_energy();
    press(kNone);
    const Feet it = feet();
    if (since == 0) did = false;
    did |= plays(it.own) == "relax2mb";
    if (!ball().own->on) return false;
    check(did && !it.own->on && std::fabs(ball().x() - it.x()) < 5, "after an attack he rolls up where he stands");
    return true;
}

bool stays_ball(uint32_t since) { return is_ball() || (press(since % 16 < 6 ? std::vector{kDown} : kNone), false); }
bool stays_samus(uint32_t since) { return !is_ball() || (press(pulse(since, kNone, kUp, 10)), false); }

// Where she is says what comes next; only on the far side of the door she comes by twice.
bool leaves(uint32_t since) {
    static bool is_up = false;
    has_full_energy();
    if (since == 0) check(!is_locked(kExit), "the way out isn't locked any more"), stands_at(her(), -1150, kGround), has_bombs();
    const float x = here().x, y = here().y;
    const auto right = [&](bool jumps) { return jumps ? std::vector{kRight, kJumps} : std::vector{kRight}; };
    is_up |= x > 1680 || y > 4850;
    is_up &= x > -1000;                              // his room is as high
    if (is_up && x > 400 && y < 4930) return press(since % 30 < 26 ? std::vector{kLeft, kJumps} : std::vector{kLeft}), false;
    if (is_up && x > 400) {
        if (stays_samus(since)) press(is_shut(kExit) ? pulse(since, {kLeft}, kFires) : std::vector{kLeft});
        return false;
    }
    if (is_up) return check(area() == "collision_camera_005", "by the door that was locked she comes back to the passage before his room"), true;
    if (x < 100) {
        const bool climbs = x > 0;
        if (stays_ball(since)) press(x < -1000 || climbs ? pulse(since, right(climbs && since % 30 < 24), kFires, climbs ? 6 : 10) : right(false));
    } else if (x < 700 && y > 4600) {
        press(right(false));
    } else if (x > 345 && x < 700 && y > 4500) {
        press({kLeft});
    } else if (x < 700) {
        if (stays_ball(since)) press(y > 4235 ? std::vector{kRight, kJumps, kFires} : right(x >= 480 && since % 24 < 16));
    } else if (x < 1000) {
        if (stays_ball(since)) press(pulse(since, right(since % 30 < 24), kFires, 6));
    } else if (is_ball() && (x < 1150 || y > 4650)) {
        press(right(false));
    } else if (stays_samus(since)) {
        press(right(since % 30 < 26));
    }
    return false;
}

const Part kParts[] = {
    {"the save before", 100, [](uint32_t since) {
        press(kNone);
        if (since == 0) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved before she was there");
        return since == 60;
    }},
    {"she walks in", 500, [](uint32_t since) {
        static bool was_open = false;
        const bool in = walks_in(since);
        was_open |= !is_shut(kEntrance);
        if (!in) return false;
        check(was_open && area() == "collision_camera_006", "the door that she opened shuts behind her");
        const Ball it = ball();
        check(it && it.own->on && !it.ai->m_is_awake && !it.ai->m_fights && feet().own && !feet().own->on, "he sleeps, rolled up, and the one on his feet isn't seen");
        check(!thing(kSpringBall)->on && deaths() == 0, "the Spring Ball isn't there");
        return true;
    }},
    {"he wakes", 400, [](uint32_t since) {
        static std::string statue;
        if (plays(thing("LE_StatueArachnus")) == "intro") statue = "intro";
        if (!wakes_him(since)) return false;
        const auto* const model = static_cast<CModelUpdaterComponent*>(feet().own->way(Way::kModelUpdater))->drawn_model();
        const ObjectMeshId* const block = model && model->model() ? model->model()->find_id(StringId("placeholder").hash()) : nullptr;
        check(block && !block->m_shown, "the block that marks a placeholder isn't seen over him");
        const Ball it = ball();
        check(statue == "intro", "both he and the statue play the intro");
        check(it.ai->m_arena_left && it.ai->m_arena_right && it.ai->m_arena_left->x == -3000 && it.ai->m_arena_right->x == -1000, "he knows the ends of the arena");
        check(is_locked(kExit) && feet().ai->m_fights, "the way out is locked, and both know of the fight");
        check(!it.own->on && std::fabs(feet().x() - it.x()) < 5, "he gets on his feet before the intro is over");
        const CSpawnPointComponent* const point = point_of(*it.own);
        const auto* const ai = feet().ai;
        check(point && point->m_area && g_nav_mesh->route(point->m_route) && point_of(*feet().own) == point && ai->spawn_shape() == point->m_area.get() && ai->spawn_route() == point->m_route, "the ball's spawn point, with its shape and its route, is the one on his feet's too");
        return true;
    }},
    {"his wave", 300, [](uint32_t since) { return is_hurt_by(since, "arachnusenergywave", "attackenergywave", "his wave goes along the ground and hurts her"); }},
    {"another wave after it", 200, [](uint32_t since) {
        static bool did = false;
        static uint32_t gone = 0, came = 0;
        if (since == 0) did = false, gone = came = 0;
        press(kNone);
        has_full_energy();
        const std::string now = plays(feet().own);
        const CEntity* const wave = sent("arachnusenergywave");
        did |= now == "attackenergywave2";
        if (!wave && !gone) gone = since + 1;
        if (wave && did && gone && !came) came = since;
        if (did && now == "attackenergywave2" && !came) return false;
        if (now.starts_with("attackenergywave")) return false;
        std::printf("  the first is gone after %u steps, the second comes after %u, and then he plays %s\n", gone, came, now.c_str());
        check(did && came > 0, "with Samus before him he sends a second wave right after the first");
        return true;
    }},
    {"he rolls up", 200, rolls_up},
    {"he rams until he gets on his feet", 900, [](uint32_t since) {
        static std::set<std::string> seen;
        static int32_t rams = 0;
        static float before = 0, rolled = 0, off = 0, least = 599, left = 0, right = -9999;
        press({});
        life_of(her())->set_life(std::max(energy(), 200.0f), false);
        const Ball it = ball();
        if (std::fabs(here().x + 2400) > 150) in_the_middle();   // he throws her
        const float x = it.x(), now = it.moves->m_rolled.x;
        if (since > 0 && it.own->on && std::fabs(x - before) > 0.01f) {
            // Without its sign, which is as he looks, and but for whole turns.
            const float by = std::fabs(std::remainder(std::fabs(now) - std::fabs(rolled), 6.2831853f)), other = std::fabs(std::remainder(std::fabs(now) + std::fabs(rolled), 6.2831853f)), wanted = std::fabs(std::remainder(std::fabs(x - before) / it.own->mC0, 6.2831853f));
            off = std::max(off, std::min(std::fabs(by - wanted), std::fabs(other - wanted)));
        }
        before = x, rolled = now, least = std::min(least, energy()), left = std::min(left, x), right = std::max(right, x);
        if (it.own->on) return seen.insert(plays(it.own)), rams = std::max(rams, it.ai->m_ram.m_rams), false;
        const CEntity* const other = it.ai->other();
        std::printf("  %d rams, from %.0f to %.0f, his turning off by %.3f at most, her energy down to %.0f; on his feet he plays %s at %.0f\n", rams, double(left), double(right), double(off), double(least), plays(other).c_str(), double(other->place.place().x));
        check(rams == 3 && seen.contains("attackraminit") && seen.contains("attackram"), "he rams three times");
        check(seen.contains("attackramwall") || seen.contains("attackramwallback"), "and bounces off the walls");
        check(left < -2850 && right > -1150, "from one end of the arena to the other");
        check(least < 599, "which hurts her");
        check(off < 0.01f, "his ball turns as far as it goes");
        check(other->on && (plays(other) == "mb2relax" || plays(other) == "mb2turn"), "then the one on his feet takes his place");
        return true;
    }},
    {"he stomps", 6000, [](uint32_t since) {
        static bool did = false, is_down = false;
        static float least = 599;
        if (since == 0) did = is_down = false, least = 599;
        press(kNone);
        did |= plays(feet().own).starts_with("attackstomp");
        if (feet().own->on) {
            has_full_energy();
            if (since % 50 == 0) stands_at(her(), feet().x() < -2000 ? -1400 : -2600, kGround);
            return false;
        }
        const CEntity* const wave = sent("floorshockwave");
        if (!wave && !is_down) return stands_at(her(), std::clamp(ball().x() + (ball().x() < -2000 ? 300 : -300), -2930.0f, -1070.0f), kGround), false;
        if (!is_down) std::printf("  the wave begins at %.0f %.0f, she is %.0f off and has %.0f\n", double(wave->place.place().x), double(wave->place.place().y), double(std::fabs(here().x - wave->place.place().x)), double(energy()));
        is_down = true;
        least = std::min(least, energy());
        if (wave) return false;
        check(did, "after as many attacks as he makes on his feet he jumps, and is the ball");
        std::printf("  the wave took %.0f\n", double(599 - least));
        check(least < 599, "a wave runs along the floor from where he comes down, and hurts her");
        return true;
    }},
    {"two more rounds", 6000, [](uint32_t since) {
        static uint32_t rounds = 0, jumps = 0, most_jumps = 0, rams = 0, stomps = 0;
        static bool was_up = false;
        static std::string before;
        if (since == 0) rounds = jumps = most_jumps = rams = stomps = 0, was_up = false, before.clear();
        has_full_energy();
        press(is_ball() ? pulse(since, kNone, kUp, 10) : kNone);
        const bool is_up = feet().own->on;
        const std::string now = plays(is_up ? feet().own : ball().own);
        if (now != before) {
            std::printf("  %u: %s\n", since, now.c_str());
            if (now == "attackraminit") ++rams;
            if (now == "attackjumpfront") ++jumps;
            if (now.starts_with("attackstomp")) ++stomps;
            before = now;
        }
        if (is_up && !was_up) ++rounds, most_jumps = std::max(most_jumps, jumps), jumps = 0;
        was_up = is_up;
        if (rounds < 4) return false;
        std::printf("  %u rams, %u jumps in a row at most, %u stomps\n", rams, most_jumps, stomps);
        check(rams > 0 && stomps > 0, "round after round goes on by itself, as the ball and on his feet");
        check(most_jumps > 0, "and as the ball he jumps too");
        return true;
    }},
    {"his fire", 12000, [](uint32_t since) { return is_hurt_by(since, "arachnusfiresplash", "attackfiresplash", "his fire comes down where she stands and hurts her"); }},
    {"a bomb", 1500, [](uint32_t since) {
        static float had = 0;
        has_full_energy();
        static bool was_ball = false;
        if (since == 0) has_bombs(), was_ball = false;
        if (!was_ball && feet().own->on) return press(is_ball() ? pulse(since, kNone, kUp, 10) : kNone), had = feet().life->life(), false;
        was_ball = true;
        if (feet().own->on) {
            const std::string now = plays(feet().own);
            std::printf("  after %u steps he plays %s\n", since, now.c_str());
            check(now == "mb2stunned" || now == "mb2stunnedback", "a bomb of hers puts him on his feet");
            check(feet().life->life() == had, "and doesn't hurt him");
            return true;
        }
        return lays_bombs(since), false;
    }},
    {"she loses", 900, [](uint32_t since) {
        static uint32_t died = 0;
        if (since == 0) life_of(her())->set_life(1, false);
        press(is_ball() ? pulse(since, kNone, kUp, 10) : kNone);
        if (!died && life_of(her())->is_dead()) died = since;
        if (!died && ball()) {
            const float x = ball().own->on ? ball().x() : feet().x();
            if (std::fabs(here().x - x) > 60 && since % 10 == 0) stands_at(her(), x, kGround);
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        if (!died || life_of(her())->is_dead() || since < died + 170) return false;
        std::printf("  she dies after %u steps, and goes on at %.0f %.0f\n", died, double(here().x), double(here().y));
        check(std::fabs(here().x + 500) < 60, "he can beat her, and she goes on before his door");
        check(!is_locked(kExit) && deaths() == 0, "nothing is locked");
        return true;
    }},
    {"again", 1200, [](uint32_t since) {
        static uint32_t in = 0;
        if (!in) return in = walks_in(since) ? since + 1 : 0, false;
        if (since == in) check(ball() && ball().own->on && !ball().ai->m_is_awake && !feet().own->on && feet().life->life() == feet().life->most(), "he sleeps again, with all his life"), check(!thing(kSpringBall)->on, "and there is no Spring Ball");
        if (!wakes_him(since - in)) return false;
        check(is_locked(kExit), "and the fight begins as before");
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the save made before is read");
        return true;
    }},
    {"the save made before", 1500, [](uint32_t since) {
        static uint32_t in = 0;
        if (since < 120) return press(kNone), false;
        if (!in) return in = walks_in(since - 120) ? since + 1 : 0, false;
        if (since == in) check(ball() && ball().own->on && !ball().ai->m_is_awake && !thing(kSpringBall)->on && deaths() == 0, "he is there after it too");
        if (!wakes_him(since - in)) return false;
        check(is_locked(kExit) && feet().ai->m_fights, "and can be fought");
        return true;
    }},
    {"she wins", 2000, [](uint32_t since) {
        static uint32_t hits = 0, died = 0;
        static float had = 0, slanted = 0;
        static bool shown = false;
        if (since == 0) slanted = g_drawer->m_slanted_view;
        const Feet it = feet();
        if (!died) has_full_energy();
        if (!died && !it.own) return check(false, "he is there"), true;
        if (!died && it.life->is_dead()) {
            died = since;
            const auto* const camera = dynamic_cast<const CAnimatedCameraCtrl*>(game_camera(game_entities())->first());
            std::printf("  he dies after %u steps at %.0f, she is at %.0f; the camera's file: %s\n", since, double(it.x()), double(here().x), camera ? camera->m_file.c_str() : "none");
            check(std::fabs(it.x() - here().x) > 499, "they are as far apart as the camera needs");
            check(camera && std::string(camera->m_file.c_str()).find("arachnus/cameras/death") != std::string::npos && is_ignored(), "the camera of his death plays, and she can't act");
            check(slanted > 0 && g_drawer->m_slanted_view == -1, "as long as it plays, a view aslant isn't shortened");
            check(life_of(*ball().own)->is_dead(), "the ball is dead with him");
        }
        if (!died && it.own->on) {
            const float now = it.life->life();
            if (now < had && ++hits == 3) it.life->set_life(5, false);   // the rest of his life is long
            had = it.life->life();
            if (since % 50 == 0) stands_at(her(), std::clamp(it.x() + 350 * it.side(), -2950.0f, -1050.0f), kGround);
            looks_at(it.x());
            return press(pulse(since, kNone, kFires, 6)), false;
        }
        press(kNone);
        if (!died) {
            if (std::fabs(here().x + 2400) > 150) in_the_middle();
            return false;
        }
        CEntity* const left = thing(kSpringBall);
        if (left->on && !shown) {
            shown = true;
            const Vector3 at = left->place.place();
            Vector3 mouth{0, 0, 0}, kept{0, 0, 0};
            const bool has_mouth = it.own && place_of_joint(*it.own, StringId("C01_Fang_SKN"), &mouth);
            g_game->m_board.get(section_of_level(), StringId("SpringBallPosition"), &kept);
            std::printf("  the Spring Ball comes %u steps later, at %.0f %.0f, and plays %s; his mouth is at %.0f %.0f\n", since - died, double(at.x), double(at.y), plays(left).c_str(), double(mouth.x), double(mouth.y));
            check(has_mouth && std::hypot(mouth.x - at.x, mouth.y - at.y) < 60 && kept.x == at.x && kept.y == at.y, "it falls out of his mouth, and its place is kept");
        }
        if (!shown || is_ignored()) return false;
        bool beaten = false;
        int32_t column = -1, row = -1;
        const uint32_t level = StringId("s020_area2").hash();
        g_game->m_board.get(level, StringId("BattleFinished"), &beaten);
        g_game->m_board.get(level, StringId("springballiconX"), &column), g_game->m_board.get(level, StringId("springballiconY"), &row);
        std::printf("  she can act again %u steps after his death; %d deaths, the sign at %d %d\n", since - died, deaths(), column, row);
        check(beaten && column >= 0 && row >= 0, "then the map has the ball's sign");
        check(g_drawer->m_slanted_view == slanted, "and a view aslant is shortened as before");
        check(deaths() == 1, "he counts as one that was beaten");
        return true;
    }},
    {"takes the ball", 1500, [](uint32_t since) {
        static uint32_t told = 0;
        if (menu().m_message.m_is_open) return told = since, press(kNone), says_yes(since % 8 < 4), false;
        if (is_on_new_page(menu())) {
            const bool is_read = new_page_is_read(menu());
            says_yes(!is_read && since % 8 < 4), goes_back(is_read && since % 8 < 4);
            return told = since, press(kNone), false;
        }
        says_yes(false), goes_back(false);
        if (!told) {
            const CEntity* const it = thing(kSpringBall);
            const float x = it ? it->place.place().x : here().x;
            return press(since < 60 ? kNone : std::vector{x < here().x ? kLeft : kRight}), false;
        }
        press(kNone);
        if (since < told + 60) return false;
        check(has("ITEM_SPRING_BALL"), "she takes the Spring Ball, with its message");
        check(!thing(kSpringBall) || !thing(kSpringBall)->on, "and it is gone");
        return true;
    }},
    // By the original's own way: the bomb block at the foot of the wall, up a wall by bombs, a block behind two fans that swallow the bombs laid
    // below the height of the Spring Ball's jump, and up on the far side of the door that was locked, back to where she came from.
    {"the way out", 900, leaves},
    {"after it all", 700, [](uint32_t since) {
        press(kNone);
        if (since == 0) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved");
        if (since == 60) check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        if (since == 200) in_the_middle();
        if (since < 300) return false;
        check(!ball() && deaths() == 1 && plays(thing("LE_StatueArachnus")) == "relaxbroken", "he is gone, and the statue stays broken");
        check(has("ITEM_SPRING_BALL") && (!thing(kSpringBall) || !thing(kSpringBall)->on), "she has the Spring Ball, and there is no other");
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
        game.ask_for_scenario(String("c10_samus"), String("s020_area2"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) { check(false, std::string(part.name) + ": it takes too long"); now = parts.size(); return; }
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() { return play(12000, 51); }
