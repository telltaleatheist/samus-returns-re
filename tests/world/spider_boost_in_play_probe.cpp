// The game itself, without a window, in Area 1, played by a gamepad's buttons: the ball holds on with L, lays a Power Bomb with R and the fire button, and is shot off by it. Off the floor to the ceiling, where it holds on again;
// off the ceiling back to the floor; off a wall to the one across, where it is let go and falls; and through a creature, which dies of it while Samus isn't hurt.
// It prints what is so on the way. With MSR_PICTURES, a folder, pictures of it are saved there, which asks the graphics card. The dump is MSR_DUMP's.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/sound/game_sounds.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/fx_component.h"

namespace {

bool is_ball() { return &who() == game_entities().m_second_player.get(); }
const CMorphBallMovement* ball() { return is_ball() ? dynamic_cast<const CMorphBallMovement*>(who().way(Way::kMovement)) : nullptr; }
bool goes(BallWay way) { return ball() && ball()->moves_as == way; }
Vector3 up() { return ball() ? Vector3{-ball()->kept_touch.m_contact.m_toward.x, -ball()->kept_touch.m_contact.m_toward.y, 0} : Vector3{0, 0, 0}; }
bool is_seen(const char* effect) {
    auto* const effects = dynamic_cast<CFXComponent*>(who().way(Way::kFX));
    const HeldEffect* const its = effects ? effects->effect(StringId(effect)) : nullptr;
    return its && its->m_object.m_on;
}

// The gamepad: these are down in this step, and the left stick lies so.
void hold(const std::vector<std::string>& controls, float x = 0, float y = 0) {
    for (const char* const each : {"l", "r", "y"}) {
        const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& one) { return std::string(each) == one.name; }) - kControls.begin());
        SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), std::find(controls.begin(), controls.end(), each) != controls.end());
    }
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, Sint16(x * 32767)), SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, Sint16(-y * 32767));
    SDL_UpdateJoysticks();
}

// What is seen and heard of a flight, from its first step to its last.
int pictured = 100;
struct Flight {
    Vector3 from{0, 0, 0}, to{0, 0, 0};
    uint32_t steps = 0;
    float fastest = 0, first_pitch = 0, last_pitch = 0;
    bool is_seen_all_along = true;

    bool goes(float x, float y) const { return std::hypot(to.x - from.x - x, to.y - from.y - y) < 2; }
};
// It holds on, lays one, and waits for what comes of it: true once a flight is over.
bool is_shot_off(uint32_t since, Flight& flight, bool holds_to_the_end = true) {
    if (!since) flight = Flight();
    const bool flies = goes(BallWay::kFlies);
    if (flies) {
        if (!flight.steps) flight.from = at();
        save("boost_" + std::to_string(++pictured));
        ++flight.steps, flight.to = at();
        flight.fastest = std::max(flight.fastest, std::hypot(ball()->speed.x, ball()->speed.y));
        flight.is_seen_all_along &= is_seen(ball()->impulse_effect.c_str()) && life().m_life > 0;
        if (const auto* const heard = look_at_sound(ball()->m_boost_sound)) flight.last_pitch = heard->pitch, flight.first_pitch = flight.first_pitch > 0 ? flight.first_pitch : heard->pitch;
    }
    if (flight.steps && !flies) return flight.to = at(), true;
    const bool holds = !flight.steps || holds_to_the_end;
    hold(!holds ? std::vector<std::string>{} : since >= 100 && since < 120 ? since >= 110 && since < 113 ? std::vector<std::string>{"l", "r", "y"} : std::vector<std::string>{"l", "r"} : std::vector<std::string>{"l"});
    return false;
}
void say(const Flight& f) {
    std::printf("  from %.0f, %.0f to %.0f, %.0f in %u steps, %.0f a second, heard at %.2f to %.2f\n", double(f.from.x), double(f.from.y), double(f.to.x), double(f.to.y), f.steps, double(f.fastest), double(f.first_pitch), double(f.last_pitch));
}
Flight flight;

const std::vector<Part> kParts = {
    {"to Area 1", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 200 || !game_entities().m_scenario || !one_called("LE_PowerUp_SpiderBall")) return false;
        auto& items = *dynamic_cast<CInventoryComponent*>(who().way(Way::kInventory));
        for (const char* const each : {"ITEM_MORPH_BALL", "ITEM_SPIDER_BALL"}) items.set(StringId(each), 1);
        for (const char* const each : {"ITEM_WEAPON_POWER_BOMB_MAX", "ITEM_WEAPON_POWER_BOMB_CURRENT"}) script::call("Game.SetItemAmount", {"morphball", each, 9.0f}), items.set(StringId(each), 9);
        who().put_at({14000, 4400, at().z});
        return true;
    }},
    {"becomes the ball", 400, [](uint32_t since) {
        hold({}, 0, since > 40 && ((since - 40) % 60 < 4 || ((since - 40) % 60 >= 8 && (since - 40) % 60 < 12)) ? -1.0f : 0.0f);
        return ball() && since > 120;
    }},
    {"off the floor", 300, [](uint32_t since) {
        if (!is_shot_off(since, flight)) return false;
        say(flight);
        check(flight.goes(0, 616) && goes(BallWay::kHolds) && up().y < -0.9f, "a Power Bomb shoots it off the floor to the ceiling, where it holds on");
        check(flight.fastest == 4000 && flight.is_seen_all_along, "at 4000 a second, with its effect");
        check(flight.first_pitch == 0.1f && flight.last_pitch > flight.first_pitch, "it is heard, higher and higher");
        check(!look_at_sound(ball()->m_boost_sound) && !is_seen(ball()->impulse_effect.c_str()), "and both are over at the ceiling");
        return true;
    }},
    {"off the ceiling", 300, [](uint32_t since) {
        if (!is_shot_off(since, flight)) return false;
        say(flight);
        check(flight.goes(0, -616) && goes(BallWay::kHolds) && up().y > 0.9f, "another one shoots it off the ceiling to the floor");
        return true;
    }},
    {"up the wall", 500, [](uint32_t since) {
        const bool there = goes(BallWay::kHolds) && up().x < -0.9f && at().y > 4500;
        hold({"l"}, there ? 0.0f : 1.0f);
        return there;
    }},
    {"off the wall", 300, [](uint32_t since) {
        if (!is_shot_off(since, flight, false)) return false;
        say(flight);
        check(flight.goes(-553, 0) && flight.steps == 5, "let go in its flight it goes on all the same, off the wall to the one across");
        check(goes(BallWay::kRolls), "and there it rolls");
        return true;
    }},
    {"falls", 200, [](uint32_t since) {
        hold({});
        if (since <= 60) return false;
        check(at().y < flight.to.y - 100, "and falls");
        return true;
    }},
    {"through a creature", 300, [](uint32_t since) {
        static float life_before = 0, energy = 0;
        static bool dies_in_flight = false;
        if (!since) who().put_at({14000, 4242, at().z}), energy = life().m_life;
        CEntity* const its = one_called("pool#gullugg@gullugg3");
        if (since && !flight.steps && its) its->put_at({14000, 4550, its->place.place().z}), life_before = life_of(*its)->life();
        const bool over = is_shot_off(since, flight);
        dies_in_flight |= goes(BallWay::kFlies) && life_before > 0 && (!its || life_of(*its)->life() <= 0);
        if (!over) return false;
        say(flight);
        std::printf("  the creature had %.0f\n", double(life_before));
        check(dies_in_flight, "a creature in its way dies of it");
        check(flight.goes(0, 616) && life().m_life == energy, "it flies on to the ceiling, and Samus isn't hurt");
        return true;
    }},
};

const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("spider-boost", 1500, 11); }
