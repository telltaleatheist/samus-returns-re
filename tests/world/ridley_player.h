// A player for the way to Ridley and for the fight with him, for first_level_probe.cpp: it looks at where he and his fire are and at what he does, as a player sees them, and says what a gamepad holds in this step, in the words
// of the .buttons files. It sets nothing. Heights are above the floor of his room. docs/ridley.md, "Played with the buttons alone".
#pragma once
#include "game/combat/guns.h"
#include "game/world/actor_class.h"
#include "game/world/collision_component.h"
#include "game/world/energy_shield.h"
#include "game/world/gun_component.h"
#include "game/world/ridley_ai.h"

namespace {

constexpr float kFloor = 2027, kShoulder = 110;

struct Fight {
    const CRidleyAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    std::string does;                                // his action
    uint32_t now = 0, begun = 0, t = 0;              // steps: all, those before his action, and those of it
    float x = 0, y = 0, vy = 0;                      // Samus
    float rx = 0, ry = 0;                            // he
    float left = 0, right = 0;                       // the ends of his room
    Vector3 head{0, 0, 0};
};
Fight eyes;

bool look_at_ridley() {
    const CRidleyAIComponent* const ai = ridley();
    if (!ai || !who()) return false;
    Fight& e = eyes;
    CEntity& own = *ai->entity;
    e.ai = ai, e.life = life_of(own), ++e.now;
    const Vector3 her = at(), his = own.place.place();
    e.vy = her.y - kFloor - e.y, e.x = her.x, e.y = her.y - kFloor;
    e.rx = his.x, e.ry = his.y - kFloor;
    e.left = ai->m_room.least.x, e.right = ai->m_room.most.x;
    const Action* const action = animation_of(own) ? animation_of(own)->action_in("FullBody") : nullptr;
    const std::string does = action ? action->name.c_str() : "";
    if (does != e.does) e.does = does, e.begun = e.now;
    e.t = e.now - e.begun;
    if (auto* const its = dynamic_cast<CCollisionComponent*>(own.way(Way::kCollision)))
        if (Collider* const head = its->find_kind(StringId("head"))) head->find_bounds(), e.head = {(head->m_bounds.least.x + head->m_bounds.most.x) / 2, (head->m_bounds.least.y + head->m_bounds.most.y) / 2 - kFloor, 0};
    static int32_t stage = -1;
    if (std::exchange(stage, ai->m_preset) != ai->m_preset) std::printf("  his stage %d, after %u steps of the way and the fight: she has %.0f\n", stage + 1, e.now, double(energy()));
    static float had = 0;
    if (energy() < had) std::printf("  she loses %.0f of %.0f: %s, step %u, he at %.0f %.0f with %.0f, she at %.0f %.0f\n", double(had - energy()), double(had), e.does.c_str(), e.t, double(e.rx), double(e.ry), double(e.life->life()), double(e.x), double(e.y));
    had = energy();
    return true;
}

bool in_air() { return !is_ball() && !on_ground(); }
bool begins(const std::string& text, const char* with) { return text.rfind(with, 0) == 0; }
std::string side(float way) { return way > 0 ? "right" : "left"; }

// In a spin; an upright jump has to become one first, by a press that gives no height.
bool spins() {
    const Action* const action = animation_of(*who()) ? animation_of(*who())->action_in("FullBody") : nullptr;
    return action && std::strstr(action->name.c_str(), "spin");
}

// In a Space Jump that way, jumping again whenever she falls below that height.
std::string flies(float way, float height) {
    static uint32_t pressed = 0;
    static bool held = false;
    if (is_ball()) return eyes.now % 8 < 4 ? "up" : "none";
    const std::string to = way == 0 ? "none" : side(way);
    const uint32_t ago = eyes.now - pressed;
    const auto presses = [&] { return held = true, pressed = eyes.now, to + "+b"; };
    if (in_air() && !spins() && ago > 1) return std::exchange(held, false) ? to : presses();   // at once: the next jump has to wait 0.4 seconds from there
    if (held && ago < 12 && (eyes.vy > 0 || ago < 3)) return to + "+b";
    if (std::exchange(held, false)) return to;       // it has to be let go first
    if (!in_air() || (eyes.vy < 0 && ago > 13 && eyes.y + 2 * eyes.vy < height)) return presses();
    return to;
}

// From the save station up the shaft and over the hills to where his scene begins.
std::string goes_to_ridley() {
    ++eyes.now;
    const Vector3 her = at();
    eyes.vy = her.y - kFloor - eyes.y, eyes.x = her.x, eyes.y = her.y - kFloor;
    if (her.y < 10150 && her.x < -21500) return flies(-22120 - her.x, 1e9f);
    return flies(1, 10500 - kFloor);
}

struct Danger {
    const CEntity* is;
    float x, y, vx, vy;
    bool wave;
};
std::vector<Danger> fire;                            // his balls and waves, and how they go on

void look_at_fire() {
    static const StringId kBalls[] = {StringId("ridleyfireball"), StringId("ridleyfireballbig"), StringId("ridleyfiresweepball")}, kWaves[] = {StringId("floorshockwave"), StringId("ridleytailprickshockwave")};
    const std::vector<Danger> were = std::exchange(fire, {});
    for (const CEntity* const one : game_entities().m_stepped.m_entities) {
        if (!one || !one->on || one->is_going || !one->actor_class) continue;
        const bool ball = std::ranges::count(kBalls, one->actor_class->name), wave = std::ranges::count(kWaves, one->actor_class->name);
        if (!ball && !wave) continue;
        Danger its{one, one->place.place().x, one->place.place().y - kFloor, 0, 0, wave};
        for (const Danger& was : were)
            if (was.is == one) its.vx = its.x - was.x, its.vy = its.y - was.y;
        fire.push_back(its);
    }
}

// In how many steps his fire reaches her if she goes that way for so many steps, 1 to the right, and jumps now or not; 60: it doesn't.
uint32_t is_safe_for(float way, bool jumps, float goes_for = 60) {
    float x = eyes.x, y = eyes.y, vy = in_air() ? eyes.vy : 0;
    if (jumps) vy = 66;
    for (float t = 1; t < 60; ++t) {
        x = std::clamp(x + (t <= goes_for ? 32 * way : 0), eyes.left + 50, eyes.right - 50);
        if (y > 0 || vy > 0) y += vy, vy = std::max(vy - 4.2f, -65.0f);
        if (y <= 0) y = 0, vy = 0;
        for (const Danger& each : fire) {
            const float dx = std::fabs(each.x + each.vx * t - x), above = each.y + each.vy * t - y;
            if (each.wave ? dx < 170 && y < 230 : dx < 190 && above > -130 && above < 290) return uint32_t(t);
        }
    }
    return 60;
}

const CGunComponent& guns() { return *static_cast<const CGunComponent*>(who()->way(Way::kGun)); }

// At his head from where she stands, shot after shot.
std::string shoots() {
    static uint32_t last = 0, aims = 0;
    aims = last + 1 == eyes.now ? aims + 1 : 1, last = eyes.now;
    const float dx = eyes.head.x - eyes.x, dy = eyes.head.y - eyes.y - kShoulder;
    const std::string aim = "@" + std::to_string(std::atan2(dy, dx) * 57.29578f) + "+l";
    if (guns().in_use() && guns().in_use()->m_name != StringId("PlasmaBeam") && eyes.now % 20 < 3) return "switch_beam";
    return aims > 2 && eyes.now % 4 < 2 ? aim + "+y" : aim;
}

// The Lightning Armor on, as long as there is Aeion for it: chosen with the D-pad, then its button, and let go again. What is held for it, with a plus before it.
std::string wears_armor() {
    static uint32_t at = 0;
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    if (!at && (!is_free() || is_ball() || (armor && armor->m_is_on) || items_of_player()->amount(StringId("ITEM_CURRENT_SPECIAL_ENERGY")) < 100)) return "";
    if (++at == 20) return at = 0, "";
    return at <= 2 ? "+dleft" : at >= 5 && at < 8 ? "+a" : "";
}

std::string fights_ridley() {
    if (!look_at_ridley()) return "none";
    look_at_fire();
    Fight& e = eyes;
    if (!is_free()) return begins(e.does, "grabsamus") ? (e.now % 8 < 4 ? "l+y" : "l") : "none";
    const float ahead = e.x - e.rx, way = ahead > 0 ? 1.0f : -1.0f, room = way > 0 ? e.right - e.x : e.x - e.left;
    const auto and_charges = [](std::string what) { return what + "+y"; };
    if (is_ball()) return begins(e.does, "attackgrab") ? "none" : e.now % 8 < 4 ? "up" : "none";
    if (begins(e.does, "attackgrab")) return e.now % 16 < 8 ? "ball" : "none";
    if (e.does == "drained") return e.t >= 8 && std::fabs(ahead) < 950 ? "x" : "l";
    if (e.does == "drainedfail") return e.now % 8 < 4 ? "l+y" : "l";
    static float over = 0;                           // she goes over him that way, as the room ends behind her
    const bool on_foot = e.ry < 400 && e.ai->m_preset > 0 && !begins(e.does, "attackstomp") && !begins(e.does, "attackland");
    const bool begun = e.t < 8, swipes = begins(e.does, "attackswipe");
    const float needs = swipes ? begun ? 1800 : 700 : begins(e.does, "attack") ? 1500 : 900;   // so much room behind her
    if (on_foot && over == 0 && !begins(e.does, "attackfireballs") && fire.empty() && (room < needs || (begun && e.does == "attackmegaswipe"))) over = -way;
    if (over != 0 && ((e.ry > 500 && std::fabs(ahead) > 700) || ahead * over > 900 || (over > 0 ? e.right - e.x : e.x - e.left) < 300)) over = 0;
    if (over != 0) return flies(over, 1000);
    if (begins(e.does, "attackfiresweep")) {         // under him before he spits, and over the wave
        static float under = 0;
        static uint32_t up = 0;
        const uint32_t pass = e.t % 91;
        if (fire.empty()) up = e.now;
        if (pass <= 28) return under = -way, std::fabs(ahead) < 350 ? and_charges(side(way)) : shoots();
        return and_charges(side(under) + (e.now - up > 0 && e.now - up < 6 ? "+b" : ""));
    }
    if (e.does == "attackfireballsground" && e.t < 24 && std::fabs(ahead) < 1500 && room > 600) return and_charges(side(way));
    static uint32_t jumped = 0;                      // she goes higher the longer the button is held
    static float jumps_to = 0;
    if (e.now < jumped) jumped = 0;
    if (jumped && e.now - jumped < 14 && (e.vy > 0 || e.now - jumped < 3)) return and_charges((jumps_to != 0 ? side(jumps_to) : "none") + "+b");
    if (const uint32_t stands = is_safe_for(0, false); stands < 30) {
        struct Way { float way; bool jumps; };
        Way best{0, false};
        uint32_t most = 0;
        for (const float goes_for : {4.0f, 8.0f, 12.0f, 18.0f, 25.0f, 60.0f})
            for (const Way each : {Way{0, false}, {way, false}, {-way, false}, {0, true}, {way, true}, {-way, true}}) {
                if (each.jumps && in_air()) continue;
                if (const uint32_t lasts = is_safe_for(each.way, each.jumps, goes_for); lasts > most) most = lasts, best = each;
            }
        if (most < 60 && stands > 8 && !in_air()) return shoots();
        if (best.jumps) jumped = e.now, jumps_to = best.way;
        return and_charges((best.way != 0 ? side(best.way) : "none") + (best.jumps ? "+b" : ""));
    }
    if (begins(e.does, "attacktailpricks")) return e.t < 32 ? shoots() : e.t < 36 ? and_charges(side(way)) : e.t < 52 ? and_charges(side(way) + "+b") : e.t < 70 ? and_charges(side(way)) : shoots();
    if (begins(e.does, "attacktailsweep")) return e.t < 12 ? side(way) : flies(e.t < 45 ? way : -way, 900);
    static float goes = 0;                           // as his attack began: away from him, or under him where the room ends
    if (e.t == 0) goes = room > 900 ? way : -way;
    if (begins(e.does, "attackstomp")) return and_charges(side(goes));
    if (begins(e.does, "attackland") || swipes || e.does == "attackmegaswipe") return room > 500 ? and_charges(side(way)) : flies(-way, 1500);
    if (in_air()) return "y";
    if (room < 900 && e.ry > 500 && fire.empty() && !(begins(e.does, "attackfire") && e.t > 40)) return and_charges(side(-way));
    if (std::fabs(ahead) < 300 && e.ry > 500) return and_charges(side(room > 1500 ? way : -way));
    return shoots();
}

std::string plays_ridley() {
    const std::string moves = fights_ridley();       // it looks at everything first
    return eyes.ai && who() ? moves + wears_armor() : moves;
}

}  // namespace
