// A player's part of the fight with the Diggernaut of Area 7, by keys alone: it looks at where the machine, its drills, lasers, rocks and the ring are, as they can be seen, and says which keys to hold in a step. It sets nothing.
// Places are counted from the middle of the machine, and heights from the floor's. docs/diggernaut.md, "Played with the buttons alone"
#pragma once
#include "diggernaut_ring_in_play.h"

#include <string>

#include "game/collision/space.h"
#include "game/world/ai_attack_component.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/inventory_component.h"

namespace {

constexpr float kPi = std::numbers::pi_v<float>, kStands = 27;
using Keys = std::vector<SDL_Scancode>;

const CAttack* attack_of(const Machine& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }

struct Danger { std::string name; Bounds2 box; };
std::vector<Danger> dangers(const Machine& it) {
    std::vector<Danger> all;
    for (CEntity* const each : game_entities().m_stepped.m_entities) {
        if (!each || !each->on || each == &her()) continue;
        auto* const its = dynamic_cast<CCollisionComponent*>(each->way(Way::kCollision));
        if (!its) continue;
        const bool rock = std::strstr(each->name.c_str(), "botrock"), laser = std::strstr(each->name.c_str(), "botlaser");
        if (each != it.own && !rock && !laser) continue;
        for (const ColliderRow& row : its->m_rows) {
            Collider* const c = row.m_collider.get();
            if (!c || !c->m_space || !c->m_shape || !((c->m_layers & kDamage) || rock)) continue;
            c->find_bounds();
            Bounds2 b = c->m_bounds;
            b.least.x -= it.at().x, b.most.x -= it.at().x, b.least.y -= kGround, b.most.y -= kGround;
            all.push_back({rock ? "rock" : row.m_name.c_str(), b});
        }
    }
    return all;
}
const Bounds2* find(const std::vector<Danger>& all, const char* name) {
    for (const Danger& each : all) if (each.name == name) return &each.box;
    return nullptr;
}

struct Sight {
    Machine it;
    const CAttack* attack = nullptr;
    std::string does;
    uint32_t t = 0, since = 0;                       // steps of its action, of the part
    float x = 0, y = 0, vx = 0, vy = 0;              // from the machine's place and the floor's height
    std::vector<Danger> bad;
};
Sight eyes;
void look(uint32_t since) {
    static std::string last;
    static uint32_t begun = 0;
    static float px = 0, py = 0;
    eyes.it = machine(), eyes.since = since;
    if (!eyes.it) return;
    eyes.attack = attack_of(eyes.it), eyes.does = plays(*eyes.it.own);
    if (eyes.does != last || since < begun) last = eyes.does, begun = since;
    eyes.t = since - begun;
    eyes.x = here().x - eyes.it.at().x, eyes.y = here().y - kGround;
    eyes.vx = eyes.x - px, eyes.vy = eyes.y - py, px = eyes.x, py = eyes.y;
    eyes.bad = dangers(eyes.it);
}

bool in_air() { return !is_ball() && (eyes.y > kStands + 3 || std::fabs(eyes.vy) > 2); }
bool spins() { return std::strstr(plays(her()), "spin"); }
// Up from a crouch or the ball; true when that is under way.
bool gets_up(Keys& keys) {
    if (!is_ball() && !begins(plays(her()), "crouch")) return false;
    if (eyes.since % 8 < 4) keys = {kUp}; else keys = {};
    return true;
}
Keys runs_to(float x, float near = 25) {
    Keys keys;
    if (gets_up(keys)) return keys;
    if (std::fabs(x - eyes.x) > near) keys.push_back(x > eyes.x ? kRight : kLeft);
    return keys;
}
// In a spin, jumping again in the air whenever she falls below that height.
Keys flies(float x, float y, float most = 1100) {
    static uint32_t pressed = 0;
    static bool held = false;
    Keys keys;
    if (gets_up(keys)) return keys;
    keys.push_back(x > eyes.x ? kRight : kLeft);
    if (eyes.since < pressed) pressed = 0;
    const uint32_t ago = eyes.since - pressed;
    if (held && (eyes.vy > 0 || ago < 3) && ago < 16 && (ago < 2 || eyes.y + eyes.vy * eyes.vy / 20.6f < most)) return keys.push_back(kJumps), keys;
    const bool now = !in_air() || (!spins() && ago > 4) || (eyes.vy < 0 && ago > 13 && eyes.y + 2 * eyes.vy < y);
    if (held) return held = false, keys;             // it has to be let go first
    if (now) held = true, pressed = eyes.since, keys.push_back(kJumps);
    return keys;
}
// Straight up, from the floor.
Keys hops(bool begin, uint32_t holds = 14) {
    static uint32_t begun = 0;
    static bool up = false;
    if (begin && !up && !in_air()) up = true, begun = eyes.since;
    if (up && eyes.since - begun > holds) up = false;
    return up ? Keys{kJumps} : Keys{};
}
Keys fires(Keys keys) {
    static const StringId kLeft("ITEM_WEAPON_MISSILE_CURRENT");
    if (static_cast<const CInventoryComponent*>(her().way(Way::kInventory))->amount(kLeft) > 0) keys.push_back(kMissiles);
    if (eyes.since % 8 < 4) keys.push_back(kFires);
    return keys;
}

EffectObject* its_effect(const Machine& it, const std::string& name) {
    return &dynamic_cast<CFXComponent*>(it.own->way(Way::kFX))->effect(StringId(name.c_str()))->m_object;
}
float points_to(const Machine& it, int which) {
    EffectObject *const beam = its_effect(it, "particleLaser0" + std::to_string(which)), *const line = its_effect(it, "laser0" + std::to_string(which));
    if (beam->m_on) return beam->m_place.angles().z - kPi / 2;
    return line->m_on ? line->m_place.angles().z : NAN;
}
float ahead(float from, float to, float way) { const float a = std::fmod((to - from) * way, 2 * kPi); return a < 0 ? a + 2 * kPi : a; }   // how far on, that way round

Keys at_rocks(bool laser) {
    constexpr float kLane = 346.4f;
    const float lane = std::clamp(std::round(eyes.x / kLane), -2.0f, 2.0f) * kLane;
    float place = lane;
    if (const auto& its = eyes.it.ai->m_rocks_and_laser; laser && its.m_prepares + its.m_burns > 0)   // out of the mark, in the gap that she shot
        if (const float mark = its.m_aim.x - eyes.it.at().x; std::fabs(mark - lane) < 200) place += mark > lane ? -125.0f : 125.0f;
    const Bounds2* near = nullptr;
    for (const Danger& each : eyes.bad)
        if (each.name == "rock" && each.box.least.x < lane + 100 && each.box.most.x > lane - 100 && each.box.most.y > 100 && (!near || each.box.least.y < near->least.y)) near = &each.box;
    if (std::fabs(eyes.x - place) > 30 || in_air()) return runs_to(place);
    if (Keys up; gets_up(up)) return up;
    return near && near->least.y < 1080 ? fires({kFreely, kUp}) : Keys{};
}

Keys at_turning_laser(int beams) {
    static float before = NAN, way = 1;
    constexpr float kMiddle = 378;
    const float first = points_to(eyes.it, 0);
    const bool burns = laser_turns(eyes.it);
    static bool known = false;                       // which way they turn is seen once they do
    if (std::isnan(first)) return known = false, before = NAN, runs_to(eyes.x > 0 ? 350.0f : -350.0f);
    if (burns && !std::isnan(before)) if (const float d = std::remainder(first - before, 2 * kPi); std::fabs(d) > 0.01f && std::fabs(d) < 0.3f) known = true, way = d > 0 ? 1 : -1;
    before = first;
    const float at = std::atan2(eyes.y - kMiddle, eyes.x);
    float behind = 9, front = 9;
    for (int i = 0; i < beams; ++i) {
        const float to = beams == 2 ? first + float(i) * kPi : points_to(eyes.it, i);
        if (std::isnan(to)) continue;
        behind = std::min(behind, ahead(to, at, way)), front = std::min(front, ahead(at, to, way));
    }
    const bool low = eyes.y < 200;
    const float gap = 2 * kPi / float(beams), kLeave = beams == 2 ? 1.0f : 0.8f;
    static bool goes = false;
    if (!burns && find(eyes.bad, "rock")) return at_rocks(false);
    if (!burns) known = false;
    if (!burns) {                                    // to the place on the floor that is farthest from what will burn
        goes = false;
        float best = 0, x = eyes.x;
        for (const float each : {-350.0f, 0.0f, 350.0f}) {
            const float a = std::atan2(kStands - kMiddle, each);
            float b = 9;
            for (int i = 0; i < beams; ++i) { const float to = beams == 2 ? first + float(i) * kPi : points_to(eyes.it, i); if (!std::isnan(to)) b = std::min(b, ahead(to, a, way)); }
            if (b < gap && b > best) best = b, x = each;
        }
        return runs_to(x);
    }
    if (!burns || !known) return {};
    if (!goes && behind < kLeave) goes = true;
    if (goes && behind > gap - 0.45f && low) goes = false;
    if (goes) {
        if (low && std::sin(at) < 0 && std::fabs(eyes.x) < 420) return runs_to(way > 0 ? 560.0f : -560.0f);
        if (!low && eyes.y > 700 && eyes.x * way < -150 && front < 1.3f) return flies(way * -560, 800);   // the way down is quicker than the beams
        float to = at + way * 0.7f;
        if (front < 0.5f) to = at;
        Vector2 next{560 * std::cos(to), kMiddle + 480 * std::sin(to)};
        if (next.y < 100 && low) return runs_to(next.x);
        if (low && beams == 2 && eyes.x * way > 300 && behind > 1.1f) return {};   // up only when there is room for it before the beam ahead
        if (beams == 2 && !low && eyes.y < 720) next.x = std::copysign(std::max(std::fabs(next.x), 460.0f), eyes.x);   // not into the head
        return flies(next.x, eyes.y > 500 && std::fabs(eyes.x) < 380 ? 800 : std::clamp(next.y, 0.0f, 800.0f));   // over the head there is less room
    }
    // A place on the floor from which one of eight directions meets the head.
    float x = 9e9f;
    for (const float each : {-350.0f, 0.0f, 350.0f}) if (std::fabs(each - eyes.x) < std::fabs(x - eyes.x)) x = each;
    if (in_air()) return {};
    if (std::fabs(x - eyes.x) > 40) return runs_to(x);
    if (Keys up; gets_up(up)) return up;
    Keys keys{kFreely, kUp};
    if (x != 0) keys.push_back(x > 0 ? kLeft : kRight);
    return fires(keys);
}

Keys at_whip() {
    static float before[2] = {0, 0};
    const Bounds2* const drill[2] = {find(eyes.bad, "drillleftcircle"), find(eyes.bad, "drillrightcircle")};
    bool comes = false;
    const bool low_on_left = drill[0] && drill[1] && drill[0]->least.x + drill[1]->least.x < 0;
    for (int i = 0; i < 2; ++i) {
        if (!drill[i]) { before[i] = 0; continue; }
        const float x = (drill[i]->least.x + drill[i]->most.x) / 2, moves = x - before[i];
        if (before[i] != 0 && drill[i]->least.y < 0 && std::fabs(moves) > 8 && (eyes.x - x) * moves > 0 && std::fabs(eyes.x - x) < 225 + 7 * std::max(std::fabs(moves), 30.0f)) comes = true;
        before[i] = x;
    }
    if (find(eyes.bad, "rock")) return at_rocks(false);
    if (const Keys keys = hops(comes, 11); !keys.empty()) return keys;
    if (in_air()) return {};
    // A little on in the way that they come, where the high one is out of her way.
    const bool right = begins(eyes.does.c_str(), "attackwhippingdrillsr2l") ? !eyes.does.ends_with("turn") : begins(eyes.does.c_str(), "attackwhippingdrillsl2r") ? eyes.does.ends_with("turn") : find(eyes.bad, "drillrightcircle") ? low_on_left : true;
    return runs_to(right ? 250.0f : -250.0f, 40);
}

Keys at_rotating() {
    float side = eyes.x > 0 ? 1.0f : -1.0f;
    if (eyes.does.ends_with("2rotdrills"))           // right after the other attack with its drills: away from where they are
        if (const Bounds2* const drill = find(eyes.bad, "drillleftcircle")) side = drill->least.x + drill->most.x > 0 ? -1.0f : 1.0f;
    const bool last = begins(eyes.does.c_str(), "attackrotatingdrills2");
    return last ? runs_to(eyes.x) : begins(eyes.does.c_str(), "attackrotatingdrillsinit") && eyes.t < 60 ? runs_to(side * 600) : flies(side * 600, 690);
}

// Where the air is drawn in: under its head.
float its_mouth() {
    Collider* const c = eyes.it.colliders().find_kind(StringId("absorptionvortex"));
    return c->find_bounds(), (c->m_bounds.least.x + c->m_bounds.most.x) / 2 - eyes.it.at().x;
}
Keys at_vortex() {
    if (in_air()) return {};
    if (!is_ball()) return eyes.since % 16 < 8 ? Keys{kBall} : Keys{};
    const float mouth = its_mouth();
    Keys keys{kFreely};
    if (std::fabs(mouth - eyes.x) < 420 && eyes.since % 8 < 4) keys.push_back(kFires);
    return keys;
}

Keys at_crushing() {
    const bool right = eyes.x > 0;
    const uint32_t t = eyes.t;
    const bool begin = (t >= 67 && t < 71) || (t >= 129 && t < 133) || (t >= 185 && t < 189);
    if (const Keys keys = hops(begin); !keys.empty()) return keys;
    if (in_air()) return {};
    return runs_to((right ? 1.0f : -1.0f) * (t < 101 ? 560.0f : 230.0f));
}

Keys at_eight() {
    const float side = eyes.x > 0 ? 1.0f : -1.0f;
    static bool rises = false;
    const Bounds2 *const low = find(eyes.bad, side > 0 ? "laser05" : "laser01"), *const third = find(eyes.bad, side > 0 ? "laser07" : "laser03");
    if (!low || !third) return rises = false, runs_to(side * 600);
    static float before = 0;
    const float at = (low->least.x + low->most.x) / 2 * side, moves = at - before;
    before = at;
    const bool first = !rises && third->least.y < 400;
    if (third->least.y > 700) rises = true;
    const Bounds2* const top = find(eyes.bad, side > 0 ? "laser08" : "laser04");
    if (first) return top->most.y < 700 && std::max(top->least.x * side, top->most.x * side) < eyes.x * side - 60 ? runs_to(side * 600) : flies(side * 600, 760, 1030);
    if (third->least.y > 600) {                      // out again: between the second and the third
        const float x = eyes.x * side;
        if (const Keys keys = hops(moves > 5 && x > at && x - at < 310, 12); !keys.empty()) { Keys all = keys; all.push_back(side > 0 ? kLeft : kRight); return all; }
        if (in_air() && at > 150 && at < x + 200 && eyes.vy > 0) return {side > 0 ? kLeft : kRight};
        return x - at > 0 ? runs_to(side * 800) : Keys{};
    }
    return flies(side * 600, 470, 0);
}

Keys plays_on() {
    const std::string name = eyes.attack ? eyes.attack->name().c_str() : "";
    if (begins(plays(her()), "grab") || is_ignored()) return {};
    if (name == "ROTATINGLASER1") return at_turning_laser(2);
    if (name == "ROTATINGLASER2") return at_turning_laser(3);
    if (name == "WHIPPINGDRILLS") return at_whip();
    if (name == "ROTATINGDRILLS") return at_rotating();
    if (name == "ROCKTHROWING") return at_rocks(false);
    if (name == "ROCK+LASER") return at_rocks(true);
    if (name == "ABSORPTIONVORTEX") return at_vortex();
    if (name == "CRUSHINGDRILLS") return at_crushing();
    if (name == "MULTIPLEPIERCINGLASER") return at_eight();
    return runs_to(eyes.x > 0 ? 350.0f : -350.0f);
}

// It lies there with the drills of its arms on the floor. The way in is at the top: as the ball that holds on she goes up the
// outside, past each of the three gates while no blade shows in it, over the edge, waits until none shows inside, and drops to the core, where she lays bombs.
Keys at_drill(bool left) {
    const float side = left ? 1.0f : -1.0f, x = eyes.x * side;
    const SDL_Scancode in = left ? kRight : kLeft, out = left ? kLeft : kRight;
    const auto turns = [&](const char* where) {
        for (const Danger& each : eyes.bad) if (begins(each.name.c_str(), left ? "drillleft" : "drillright") && each.name.ends_with(where)) return true;
        return false;
    };
    const bool down = turns("downout"), falls = eyes.does.find("init") != std::string::npos && (eyes.t < 60);
    static uint32_t opened = 0;
    if (down || falls || eyes.since < opened) opened = eyes.since;   // the lowest gate is open since then
    const bool blades_in = turns("downin") || turns("middlein") || turns("upin");
    if (!is_ball()) {
        if (in_air()) return {};
        if (std::fabs(x - (falls ? 500 : 640)) > 40) return runs_to(side * (falls ? 500.0f : 640.0f));
        if (falls) return {};
        return eyes.since % 16 < 8 ? Keys{kBall} : Keys{};
    }
    if (x > 860 && eyes.y < 510) return eyes.y < 30 && takes_bombs(eyes.it) && eyes.since % 8 < 4 ? Keys{kFires} : Keys{};
    if (x > 760 && eyes.y > 480) return blades_in ? Keys{kFreely} : Keys{in};
    if (eyes.y > 500) return {kFreely, in, kUp};
    const char* const next = eyes.y < 40 ? "" : eyes.y < 115 ? "middleout" : eyes.y > 235 && eyes.y < 320 ? "upout" : "";
    if (eyes.y > -30) return *next && turns(next) ? Keys{kFreely} : Keys{kFreely, kUp};
    if (!down && !falls && eyes.since - opened < 60) return x > 730 ? Keys{kFreely, kUp} : Keys{kFreely, in};
    return x > 680 ? Keys{out} : x < 630 ? Keys{in} : Keys{};
}

// The ring around its head, in the last stage. She waits above it while there is lightning, comes down on it as the ball that holds
// on, and lays a bomb at a contact when the ring is about to rest with one of the small ring's behind.
bool is_lit() {
    static const StringId kHurts("stundamage");
    for (Collider* const each : eyes.it.colliders().all_of_kind(kHurts)) if (each->m_layers & kDamage) return true;
    return false;
}
Keys at_ring() {
    const DiggernautRing& ring = eyes.it.ai->m_ring;
    const Vector2 middle{ring.m_big.m_at.x - eyes.it.at().x, ring.m_big.m_at.y - kGround};
    static uint32_t fired = 0, dark = 0, lit = 0, last_dark = 0, last = 0;
    if (eyes.since < last) fired = dark = lit = 0;
    last = eyes.since;
    if (is_lit()) dark = 0, lit = lit ? lit : eyes.since; else lit = 0, dark = dark && eyes.since < last_dark + 5 ? dark : eyes.since, last_dark = eyes.since;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her().way(Way::kMovement));
    const bool rides = ball && ball->moves_as == BallWay::kRidesAlong, turns = begins(eyes.does.c_str(), "finalstun") && !eyes.does.ends_with("init");
    const float dx = eyes.x - middle.x, dy = eyes.y - middle.y, angle = std::atan2(dy, dx), to_rest = ring.m_rests_for > 0 ? 9.0f : kSixth - std::fmod(ring.m_angle, kSixth);
    const bool comes = !turns || is_lit() || (dark && eyes.since - dark > 85);    // the lightning
    if (!is_ball()) {
        if (!turns || (lit ? eyes.since - lit < 70 : comes)) return runs_to(eyes.x > 0 ? 800.0f : -800.0f);
        if (comes) return flies(0, 780);
        if (eyes.y > 720 && std::fabs(dx) < 60 && eyes.vy < 0) return eyes.since % 4 < 2 ? Keys{kBall, kFreely} : Keys{kFreely};
        return flies(0, 780);
    }
    if (eyes.y < 0) return eyes.since % 8 < 4 ? Keys{kUp} : Keys{};
    if (comes) return {dx > 0 ? kRight : kLeft};
    if (!rides) return {kFreely};
    Keys keys{kFreely};
    if (to_rest < 0.18f && eyes.since > fired + 30) {
        for (int i = 0; i < 3; ++i) {
            const Vector2 now{ring.m_big.m_toward[i].x, ring.m_big.m_toward[i].y}, there = turned(now, -to_rest);
            if (!ring.m_big.m_there[i] || (now.x * dx + now.y * dy) / std::hypot(dx, dy) < 0.955f) continue;
            for (int k = 0; k < 3; ++k)
                if (const Vector2 behind = turned(Vector2{ring.m_small.m_toward[k].x, ring.m_small.m_toward[k].y}, to_rest); ring.m_small.m_there[k] && there.x * behind.x + there.y * behind.y > 0.94f) fired = eyes.since;
        }
    }
    if (fired && eyes.since < fired + 6) keys.push_back(kFires);
    if (to_rest < 1.1f) {                            // to the nearest one that will rest where one of the small ring's does
        float best = 9;
        for (int i = 0; i < 3; ++i) {
            const Vector2 now{ring.m_big.m_toward[i].x, ring.m_big.m_toward[i].y}, there = turned(now, -to_rest);
            for (int k = 0; ring.m_big.m_there[i] && k < 3; ++k)
                if (const Vector2 behind = turned(Vector2{ring.m_small.m_toward[k].x, ring.m_small.m_toward[k].y}, to_rest); ring.m_small.m_there[k] && there.x * behind.x + there.y * behind.y > 0.94f)
                    if (const float off = std::remainder(std::atan2(now.y, now.x) - angle, 2 * kPi); std::fabs(off) < std::fabs(best)) best = off;
        }
        if (best != 9 && std::fabs(best) > 0.08f) {
            const float way = best > 0 ? 1 : -1, tx = -dy * way, ty = dx * way;
            keys.push_back(std::fabs(tx) > std::fabs(ty) ? (tx > 0 ? kRight : kLeft) : ty > 0 ? kUp : kDown);
        }
    }
    return keys;
}

}  // namespace
