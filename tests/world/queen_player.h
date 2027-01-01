// A player's part of the fight with the Metroid Queen of Area 10, by a gamepad's stick and the keys alone: it looks at where she, her mouth, her arcs and her balls of plasma are, as they can be seen, and says what to hold in a step.
// It sets nothing. Heights are from the floor's. docs/queen.md, "Played with the buttons alone"
#pragma once
#include <array>

#include "queen_in_mouth.h"

#include "game/world/energy_shield.h"
#include "game/world/queen_plasma_arc.h"

namespace {

using Keys = std::vector<SDL_Scancode>;
constexpr float kFloorsHeight = 11230;

int frame_of_ball() { return animation_of(her())->frame_in("FullBody"); }

// The stick, of a gamepad that SDL makes up.
void push(float x, float y) {
    static SDL_Joystick* const pad = [] {
        for (const char* const off : {SDL_HINT_JOYSTICK_HIDAPI, SDL_HINT_JOYSTICK_MFI, SDL_HINT_JOYSTICK_IOKIT}) SDL_SetHint(off, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        const bool ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD) && keyboard->start();
        SDL_Joystick* const its = ready ? SDL_OpenJoystick(SDL_AttachVirtualJoystick(&what)) : nullptr;
        if (!its) return check(false, "SDL has a made-up gamepad"), its;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(its, trigger, SDL_JOYSTICK_AXIS_MIN);
        return its;
    }();
    if (!pad) return;
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, Sint16(x * 32767));
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, Sint16(-y * 32767));
    SDL_UpdateJoysticks();
}
float has(const char* item) { return items_for(her())->amount(StringId(item)); }

// Her Lightning Armor on or off: chosen with an arrow key, and then the ability's button, let go again.
void wears_armor(bool on) {
    static uint32_t at = 0;
    const auto key = [](SDL_Scancode which, bool down) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = which, event.key.down = down;
        keyboard->handle_event(event);
    };
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    if (!at && (!armor || armor->m_is_on == on)) return;
    ++at;
    if (at == 1 || at == 3) key(SDL_SCANCODE_LEFT, at == 1);
    if (at == 5 || at == 8) key(SDL_SCANCODE_L, at == 5);
    if (at == 20) at = 0;
}

struct Sight {
    Queen it;
    std::string does;
    uint32_t t = 0, since = 0;                       // steps of her action, of the part
    float x = 0, y = 0, vx = 0, vy = 0;              // Samus
    Vector3 mouth{0, 0, 0};
    bool is_ahead = false, is_open = false;
    bool on_floor = false, on_ceiling = false, on_wall = false;   // her arcs
};
Sight eyes;
void sees(uint32_t since) {
    static uint32_t begun = 0;
    static float px = 0, py = 0;
    const std::string last = eyes.does;
    eyes = {};
    eyes.it = queen(), eyes.since = since;
    eyes.x = here().x, eyes.y = here().y - kFloorsHeight, eyes.vx = eyes.x - px, eyes.vy = eyes.y - py, px = eyes.x, py = eyes.y;
    if (!eyes.it) return;
    eyes.does = plays(*eyes.it.own);
    if (eyes.does != last || since < begun) begun = since;
    eyes.t = since - begun, eyes.mouth = mouth();
    eyes.is_ahead = eyes.it.at().x > eyes.it.ai->m_place.x + 300;
    eyes.is_open = !action_has(*eyes.it.own, "Queen Ignore Mouth Damage");
    for (const ObjectRef& each : eyes.it.ai->m_arcs) {
        const auto* const its = dynamic_cast<const CQueenPlasmaArcCollision*>(each.get());
        const auto* const seen = its ? dynamic_cast<const CQueenPlasmaArcComponent*>(its->m_seen.get()) : nullptr;
        if (!seen) continue;
        const float x = seen->m_began.x, y = seen->m_began.y - kFloorsHeight;
        (y < 40 && x < 1450 ? eyes.on_floor : y > 800 && x < 1450 ? eyes.on_ceiling : eyes.on_wall) = true;
    }
}
bool does(const char* begins) { return eyes.does.rfind(begins, 0) == 0; }

bool is_up() { return !is_ball() && (eyes.y > 105 || std::fabs(eyes.vy) > 2); }
bool spins() { return std::strstr(plays(her()).c_str(), "spin"); }
// Up from a crouch or the ball; true while that is under way.
bool gets_up(Keys& keys) {
    if (!is_ball() && !plays(her()).starts_with("crouch")) return false;
    keys = eyes.since % 8 < 4 ? Keys{kUp} : Keys{};
    return true;
}
Keys runs_to(float x, float near = 30) {
    Keys keys;
    if (!gets_up(keys) && std::fabs(x - eyes.x) > near) keys.push_back(x > eyes.x ? kRight : kLeft);
    return keys;
}
// In a Space Jump, jumping again whenever she falls below that height.
Keys flies(float x, float y, uint32_t holds_for = 16) {
    static uint32_t pressed = 0;
    static bool held = false;
    Keys keys;
    if (gets_up(keys)) return keys;
    keys.push_back(x > eyes.x ? kRight : kLeft);
    if (eyes.since < pressed) pressed = 0;
    const uint32_t ago = eyes.since - pressed;
    if (held && (eyes.vy > 0 || ago < 3) && ago < holds_for) return keys.push_back(kJumps), keys;
    if (std::exchange(held, false)) return keys;     // it has to be let go first
    if (!is_up() || (!spins() && ago > 4) || (eyes.vy < 0 && ago > 13 && eyes.y + 2 * eyes.vy < y)) held = true, pressed = eyes.since, keys.push_back(kJumps);
    return keys;
}
// When a missile gets to her mouth while it is open, by the steps of what she does.
bool is_worth_a_missile() {
    struct Window { const char* what; uint32_t from, to; };
    for (const Window& each : {Window{"attackplasmaarcwalldown", 84, 154}, {"attackplasmaballs", 46, 60}, {"attackwalkfront", 14, 60}, {"attackwalkback", 14, 80}, {"attackroarinit", 0, 16}, {"attackshortassault", 0, 28}, {"stun", 0, 1000}})
        if (does(each.what)) return eyes.t >= each.from && eyes.t < each.to;
    return false;
}
// At her open mouth from where she stands: a missile where it is worth one, else the beam.
Keys shoots(bool supers) {
    static uint32_t last = 0;
    if (eyes.since < last) last = 0;
    const float x = eyes.mouth.x - eyes.x, y = eyes.mouth.y - kFloorsHeight - eyes.y - 20, far = std::hypot(x, y);
    push(x / far, y / far);
    Keys keys{kFreely};
    const bool worth = is_worth_a_missile(), super = worth && supers && has("ITEM_WEAPON_SUPER_MISSILE_CURRENT") > 0, missile = !super && worth && has("ITEM_WEAPON_MISSILE_CURRENT") > 0;
    if (super) keys.push_back(kSupers);
    else if (missile) keys.push_back(kMissiles);
    if (eyes.since - last >= (super ? 14 : missile ? 8 : 5)) last = eyes.since;
    if ((worth || eyes.is_open) && eyes.since - last < (missile || super ? 4 : 2)) keys.push_back(kFires);
    return keys;
}
Keys stands_and_shoots(float x, bool supers, float near = 60) {
    if (is_up()) return Keys{};
    if (Keys keys; gets_up(keys)) return keys;
    if (Keys keys = runs_to(x, near); !keys.empty()) return keys;
    return shoots(supers);
}

// Her balls of plasma, and where they will be. They take the same ways each time, so she knows those that she has seen once; else they go on as they do.
struct Balls {
    using All = std::array<Vector2, 8>;
    All at{}, by{};
    std::vector<All> seen;                           // at each step since they came
    size_t age = 0;
    bool are_there = false;
    void look() {
        auto* const its = dynamic_cast<CEntity*>(eyes.it.ai->m_balls.get());
        const bool before = std::exchange(are_there, false);
        for (size_t i = 0; its && i < at.size(); ++i) {
            Matrix joint;
            auto* const drawn = its->way(Way::kModelUpdater)->drawn_model();
            if (!drawn || !drawn->joint_place(StringId(("C0" + std::to_string(i + 1) + "_Ball_SKN").c_str()), joint)) return;
            const Vector2 now{joint.rows[0][3], joint.rows[1][3] - kFloorsHeight};
            by[i] = before ? Vector2{now.x - at[i].x, now.y - at[i].y} : Vector2{0, 0}, at[i] = now;
        }
        are_there = its;
        age = before && its ? age + 1 : 0;
        if (its && seen.size() == age) seen.push_back(at);
    }
    Vector2 later(size_t i, uint32_t t) const { return age + t < seen.size() ? seen[age + t][i] : Vector2{at[i].x + by[i].x * float(t), at[i].y + by[i].y * float(t)}; }
    // In how many steps one hits her, if she is there after each number of them.
    template <typename Goes> uint32_t hit_in(Goes goes, float half_high, uint32_t ahead = 18) const {
        for (uint32_t t = 0; are_there && t < ahead; ++t) {
            const Vector2 she = goes(float(t));
            for (size_t i = 0; i < at.size(); ++i) {
                const Vector2 ball = later(i, t);
                const float x = std::max(0.0f, std::fabs(ball.x - she.x) - 40), y = std::max(0.0f, std::fabs(ball.y - she.y) - half_high);
                if (std::hypot(x, y) < 58) return t;
            }
        }
        return ahead;
    }
};
Balls plasma;

bool goes_for_sure = false;                          // she has looked where they are
// Whether none is on her way up to the ceiling at that place.
bool may_climb(float x) {
    const auto climbs = [x](float t) { return Vector2{eyes.x + std::clamp(x - eyes.x, -20 * t, 20 * t), t < 22 ? eyes.y + 67 * t - 2.05f * t * t : std::min(828.0f, 620 + 67 * (t - 22))}; };
    return plasma.hit_in(climbs, 50, 32) >= 32;
}
// What she wanted, or what keeps her from a ball that comes.
Keys unless_hit(const Keys& wanted) {
    const bool holds = is_ball() && ball()->moves_as == BallWay::kHolds, rolls = is_ball();
    if (!plasma.are_there || is_up() || std::exchange(goes_for_sure, false) || (rolls && !holds && eyes.y > 60)) return wanted;
    const auto way = [&](const Keys& keys) { return float(std::ranges::count(keys, kRight)) - float(std::ranges::count(keys, kLeft)); };
    const float fast = holds ? 8 : 18, high = rolls ? 45 : 92;
    const auto lasts = [&](float to) { return plasma.hit_in([&](float t) { return Vector2{std::clamp(eyes.x + to * fast * t, 0.0f, 1458.0f), eyes.y}; }, high); };
    const float to = std::ranges::count(wanted, kFreely) && !rolls ? 0 : way(wanted);
    uint32_t best = lasts(to);
    if (best >= 18) return wanted;
    Keys keys = wanted;
    for (const float other : {0.0f, -1.0f, 1.0f}) {
        if (const uint32_t its = lasts(other); its > best) {
            best = its, keys = holds ? Keys{kFreely} : Keys{};
            if (other != 0) keys.push_back(other < 0 ? kLeft : kRight);
        }
    }
    return push(0, 0), keys;
}

// Under the ceiling as the Spider Ball: up in a Space Jump, there the ball, and it takes hold.
Keys hangs(float x) {
    if (!is_ball()) {
        if (!is_up() && eyes.t < 125 && !may_climb(x)) {   // not yet
            const float to = std::clamp(x, eyes.x - 60, eyes.x + 60);
            goes_for_sure = plasma.hit_in([to](float t) { return Vector2{eyes.x + std::clamp(to - eyes.x, -18 * t, 18 * t), eyes.y}; }, 92, 6) >= 6;
            return runs_to(x, 15);
        }
        goes_for_sure = true;
        Keys keys = flies(x, 620);
        // The ball keeps her speed, but not once her head was at the ceiling.
        if (eyes.vy > 50 && eyes.y > 650 && eyes.y < 740) keys.push_back(kBall);
        return keys;
    }
    if (Keys keys; ball() && ball()->moves_as != BallWay::kHolds && eyes.y < 300) return gets_up(keys), keys;
    return {kFreely};
}
// Down from the ceiling, where no ball is on the way.
Keys drops() {
    // Some steps after she lets go.
    const auto is_clear = [](float after) {
        const auto falls = [after](float t) {
            const float for_steps = std::max(0.0f, t - after);
            return Vector2{eyes.x + eyes.vx * 4 * (1 - std::pow(0.77f, t)), std::max(12.0f, eyes.y - 2.05f * for_steps * for_steps)};
        };
        return plasma.hit_in(falls, 41, 30) >= 30;
    };
    goes_for_sure = is_clear(0) && is_clear(1.5f) && is_clear(3);
    if (goes_for_sure) return Keys{};
    static bool to_left = true;
    if (eyes.x < 900 || eyes.x > 1250) to_left = eyes.x > 1000;
    return {kFreely, to_left ? kLeft : kRight};
}

// As the ball where neither the balls nor her beams along the ceiling and down the wall come, and she can't strike.
Keys ducks() {
    if (is_up()) return Keys{};
    if (!is_ball()) return std::fabs(eyes.x - 920) < 60 ? (eyes.since % 8 < 4 ? Keys{kBall} : Keys{}) : Keys{eyes.x > 920 ? kLeft : kRight};
    return std::fabs(eyes.x - 920) < 20 ? Keys{} : Keys{eyes.x > 920 ? kLeft : kRight};
}

bool with_bombs = true;                              // else she stays out of her mouth after the last stagger, and only shoots
// While she staggers: before her bite, a blow as it comes, the Grapple Beam into her open mouth, and a long pull. Then she rolls in as the ball, with a Power Bomb.
bool in_stagger() {
    if (!with_bombs && eyes.it.ai->m_staggered_last && !(ball() && ball()->is_inside_queen()) && !does("staggergiantbite")) return false;
    return does("stagger") || does("attacksynchrofail") || does("yank") || does("stun") || eyes.it.ai->is_grappled() || (ball() && ball()->is_inside_queen());
}
Keys in_her_stagger() {
    static float before_her = 0;
    if (does("stagger") && !does("staggergiantbite")) before_her = eyes.it.at().x + 1054;   // where the blow gets to her as she bites
    static float bombs = 0;                          // as she went in
    const bool beats = eyes.since % 8 < 4;
    if (!ball() || !ball()->is_inside_queen()) bombs = has("ITEM_WEAPON_POWER_BOMB_CURRENT");
    else {
        if (ball()->m_is_led_in) return Keys{};
        if (frame_of_ball() < 100) return {kLeft};
        if (has("ITEM_WEAPON_POWER_BOMB_CURRENT") < bombs) return Keys{};   // one is enough
        return beats ? Keys{kMissiles, kFires} : Keys{kMissiles};
    }
    if (eyes.it.ai->is_stunned()) {
        if (is_ball()) return {kLeft};
        return beats ? Keys{kBall} : Keys{};
    }
    if (eyes.it.ai->is_in_pull()) return {kFreely, kRight, kFires};
    if (does("attacksynchrofail")) {
        Keys keys = aims();
        if (takes_hold() && eyes.since % 20 > 4) keys.push_back(kFires);
        return keys;
    }
    if (does("staggergiantbite")) {
        const int frame = animation_of(*eyes.it.own)->frame_in("FullBody");
        if (frame >= 14 && frame < 40 && eyes.x > before_her) return {kLeft};
        return frame >= 48 && frame < 51 ? Keys{kStrikes} : Keys{};
    }
    return is_up() ? Keys{} : runs_to(before_her + 220, 40);
}

// What she does about what the Queen does.
Keys wants() {
    if (in_stagger()) return in_her_stagger();
    if (plasma.are_there && is_ball() && ball()->moves_as != BallWay::kHolds && eyes.y > 60 && eyes.vy <= 0) return Keys{};   // on her way down
    const bool floor_comes = does("attackplasmaarcfloor") && !eyes.on_floor && eyes.t < 170, both = does("attackplasmaarcfloor2wall");
    const bool holds = is_ball() && ball()->moves_as == BallWay::kHolds && eyes.y > 600;
    const bool balls = plasma.are_there;
    // The far wall, while the floor still burns and she is at the ceiling.
    if (does("attackplasmaarcceiling2wallinit") && eyes.on_floor && is_ball() && ball()->moves_as == BallWay::kHolds) return eyes.y > 420 ? Keys{kFreely, kRight} : Keys{kFreely};
    const bool soon_free = does("attackplasmaarcfloorslow") && eyes.t > 48;   // the ceiling, that burnt before it
    if (both || (holds && eyes.on_floor) || ((!eyes.on_ceiling || soon_free) && (eyes.on_floor || (floor_comes && (balls || eyes.t > 40))))) return hangs(does("attackplasmaarcfloorslow") ? 880 : 1080);
    if (eyes.on_floor || (floor_comes && eyes.t > 105)) return flies(eyes.on_ceiling || does("attackplasmaarcceiling") ? 700 : 900, 260, does("attackplasmaarcceiling") ? 4 : 16);
    if (holds && !does("attackplasmaballs") && !(does("relax") && eyes.it.ai->m_arcs.empty()) && !floor_comes) return drops();
    if ((does("attackplasmaballs") && eyes.t > 25) || (does("relax") && balls && (holds || eyes.it.ai->m_arcs.empty()))) return hangs(1080);
    if ((balls && does("attackplasmaarcwalldown")) || does("attackplasmaarcceiling")) return ducks();
    if (does("attackcrushing") && eyes.is_ahead) {   // a jump at the far wall, over her head as it comes down
        constexpr uint32_t kJumpsAt = 48;
        if (eyes.t <= 38 || eyes.t >= 88) return stands_and_shoots(1440, false);
        return eyes.t >= kJumpsAt && eyes.t < kJumpsAt + 16 ? Keys{kRight, kJumps} : Keys{kRight};
    }
    if (does("attackwalkfront") || (eyes.is_ahead && !does("attackwalkback"))) return stands_and_shoots(1330, does("attackwalkfront"));
    if (does("attackwalkback")) return stands_and_shoots(1100, true, 300);
    if (does("attackroar")) {
        if (!is_ball()) return eyes.since % 8 < 4 ? Keys{kBall} : Keys{};
        return eyes.x > 900 ? Keys{kFreely, kLeft} : Keys{kFreely};
    }
    if (balls) return ducks();
    return stands_and_shoots(does("attackplasmaarcwalldown") ? 820 : 920, does("attackplasmaarcwalldown"), 25);
}
Keys plays_on() {
    push(0, 0);
    wears_armor(eyes.it.ai->is_stunned() || (ball() && ball()->is_inside_queen()));
    if (eyes.since < 3) return {kSwitchesBeam};      // to the Ice Beam
    plasma.look();
    return unless_hit(wants());
}

}  // namespace
