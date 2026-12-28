// The game itself, without a window, in Area 2, at the tunnel below a missile tank through which glowflies run, one after another. With the two blocks in its floor standing each runs all along it and goes into
// the hole under the tank; it bursts at Samus in its way, which hurts her; frozen it stands, and goes on. Once a bomb has opened the floor the next one goes down there, to another hole. Behind it
// Samus climbs into the tunnel as the Spider Ball, gets to the tank above its end before the next one comes, and takes it. She is put before the tunnel and once into it, and the hits are made up.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/world/frozen_component.h"
#include "game/world/glowfly_ai.h"
#include "platform/input/controls.h"

namespace {

constexpr const char *kLevel = "s020_area2", *kTank = "LE_Item_006", *kMost = "ITEM_WEAPON_MISSILE_MAX";
constexpr Vector3 kAside{-9658, -4350, 0}, kUnderBlocks{-9300, -4350, 0}, kInTunnel{-9700, -4150, 0};
constexpr float kTunnel = -4200;                     // its floor

struct Glowfly {
    CEntity* entity = nullptr;
    CGlowflyPuzzleAIComponent* ai = nullptr;
};
Glowfly glowfly() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (auto* const ai = dynamic_cast<CGlowflyPuzzleAIComponent*>(one->way(Way::kAI)); ai && !one->is_going) return {one, ai};
    return {};
}
bool plays(const Glowfly& it, const char* action) { return it.entity && actions_of(*it.entity) == action; }

bool is_ball() { return &who() == game_entities().m_second_player.get(); }
void hold(Control which, bool on) {
    const int source = gamepad_source(ControlSettings{}.buttons[which][0]);
    if (source < SDL_GAMEPAD_BUTTON_COUNT) SDL_SetJoystickVirtualButton(pad, source, on);
    else SDL_SetJoystickVirtualAxis(pad, source == kLeftTrigger ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, on ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    SDL_UpdateJoysticks();
}

// One glowfly from where it comes out to where it goes in.
struct Run {
    bool began = false, over = false, was_seen = false;
    float left = 0, low = 0;
    // True once it is gone.
    bool follow() {
        const Glowfly it = glowfly();
        if (!was_seen && plays(it, "burrowexit")) was_seen = true, left = low = 0;
        if (was_seen && it.entity) {
            left = std::min(left, it.entity->place.place().x), low = std::min(low, it.entity->place.place().y);
            over |= plays(it, "burrowenter");
        }
        return was_seen && !it.entity;
    }
} way;

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since <= 60 || std::string(kLevel) != g_game->m_scenario.c_str() || g_game->m_scenario_is_loading) return false;
        for (const char* const item : {"ITEM_VARIA_SUIT", "ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB", "ITEM_SPIDER_BALL"}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
        return true;
    }},
    {"the ball", 200, [](uint32_t since) {
        if (!since) put({-9700, -4600, 0}, -1);
        if ((since >= 20 && since < 24) || (since >= 40 && since < 44)) push(0, -1);
        return since > 100 && (check(is_ball(), "she is the ball"), true);
    }},
    {"with the blocks", 500, [](uint32_t since) {
        if (!since) way = {};
        if (since < 3) who().put_at(kAside);
        const Glowfly it = glowfly();
        static bool ran = false, saved = false;
        ran |= plays(it, "run");
        if (!saved && plays(it, "run") && it.entity->place.place().x < -9500) saved = true, save("glowfly_runs");
        if (!way.follow()) return false;
        std::printf("  it gets to %.0f, no lower than %.0f\n", double(way.left), double(way.low));
        check(ran && way.over && way.left < -10500 && way.left > -10700 && way.low >= kTunnel, "it runs through the tunnel and goes into the hole under the tank");
        check(life().m_life == life().m_most, "Samus beside the tunnel isn't hurt");
        return true;
    }},
    {"in its way", 500, [](uint32_t since) {
        static bool met = false, grew = false;
        static uint32_t hurt = 0;
        static const CEntity* which = nullptr;
        const Glowfly it = glowfly();
        if (!hurt && !(met && it.entity && it.ai->m_bursts)) who().put_at(kInTunnel);
        if (!since) met = false;
        met |= plays(it, "run");
        const float lost = life().m_most - life().m_life;
        if (it.entity && it.ai->m_light && it.ai->m_light_size > 0) {
            if (!grew) check(it.ai->m_bursts, "it bursts at Samus in the tunnel");
            grew = true;
        }
        static bool saved = false;
        if (grew && !saved && it.entity && it.ai->m_light_size > 0.35f) saved = true, save("glowfly_bursts");
        if (!hurt && lost > 0) {
            hurt = since, which = it.entity;
            std::printf("  it took %.1f of %.0f\n", double(lost), double(it.entity ? it.ai->m_its_own->burst_damage() : 0));
            check(it.entity && lost > 0 && lost < it.ai->m_its_own->burst_damage(), "that hurts her, less in the Varia Suit");
        }
        if (!hurt || since < hurt + 10) return false;
        who().put_at(kAside);
        if (it.entity == which) return false;
        check(true, "and it is gone");
        life().set_life(life().m_most, false);
        return true;
    }},
    {"frozen", 700, [](uint32_t since) {
        static uint32_t froze = 0;
        static float stood = 0;
        static bool stayed = true, thawed = false;
        if (since < 3) who().put_at(kAside), froze = 0, way = {};
        const Glowfly it = glowfly();
        const bool gone = way.follow();
        if (!froze && plays(it, "run") && it.entity->place.place().x < -9600) {
            Hit one{};
            one.m_by = &who(), one.m_kinds = kIceBeam, one.m_damage = 1;
            life_of(*it.entity)->hit(one);
            froze = since, stood = it.entity->place.place().x;
            check(is_frozen(*it.entity), "an ice beam freezes it");
        }
        if (froze && since == froze + 20) save("glowfly_frozen");
        if (froze && it.entity && !thawed) {
            if (is_frozen(*it.entity)) stayed &= std::fabs(it.entity->place.place().x - stood) < 30;
            else thawed = true;
        }
        if (!gone) return false;
        check(froze && stayed && thawed, "it stands as long as it is frozen");
        check(way.over && way.left < -10500, "and then goes on to its hole");
        return true;
    }},
    {"a bomb", 500, [](uint32_t since) {
        static uint32_t dropped = 0;
        const Glowfly it = glowfly();
        if (since < 3) who().put_at(kUnderBlocks), dropped = 0, way = {};
        if (!dropped && since > 30 && plays(it, "run") && it.entity->place.place().x < -9900) dropped = since;   // for the one after it
        hold(kY, dropped && since >= dropped && since < dropped + 4);
        if (dropped && since > dropped + 45 && at().x > -9560) push(-1, 0);
        if (!dropped || since < dropped + 10) return false;
        way.was_seen &= since > dropped + 45;
        static bool saved = false;
        if (!saved && way.was_seen && it.entity && it.entity->place.place().y < -4700) saved = true, save("glowfly_goes_down");
        if (!(since > dropped + 45 && way.follow())) return false;
        std::printf("  it gets to %.0f, and as low as %.0f\n", double(way.left), double(way.low));
        check(way.over && way.low < -4900 && way.left > -10300, "through the hole that a bomb made in the floor the next one goes down to its other hole");
        check(life().m_life == life().m_most, "past Samus, who isn't hurt");
        return true;
    }},
    {"to the tank", 900, [](uint32_t since) {
        static uint32_t dropped = 0, climbs = 0;
        static float before = 0;
        const Glowfly it = glowfly();
        if (since < 3) who().put_at(kUnderBlocks), before = has(kMost);
        if (!dropped && since > 30 && plays(it, "burrowenter")) dropped = since;
        hold(kY, dropped && since < dropped + 4);
        if (!dropped || since < dropped + 45) return false;
        if (!climbs && at().x > -9560) push(-1, 0);
        if (!climbs && it.entity && it.entity->place.place().y < -4500) climbs = since;   // it is past
        if (!climbs) return false;
        // Along the ceiling, up the wall and through the tunnel; then up its end, back under the shelf, round its edge and on to it.
        static int leg = 0;
        const Vector3 now = at();
        const bool is_there[] = {now.x > -9392, now.y > -4180, now.x < -10850, now.y > -4144, now.x > -10362, now.y > -3970};
        if (leg < 6 && is_there[leg]) ++leg;
        hold(kL, leg != 2);
        if (leg == 0) now.y < -4345 ? push(0, 1) : push(1, 0);
        else if (leg % 2 == 1) push(0, 1);
        else push(leg == 4 ? 1.0f : -1.0f, 0);
        static bool saved = false;
        if (leg == 6 && !saved && now.x < -10450) saved = true, save("glowfly_tank");
        press_a(leg == 6 && since % 8 < 4 && one_called(kTank));   // the message about it
        if (has(kMost) == before && since < 850) return false;
        std::printf("  %u steps after it went by missiles %.0f, before %.0f\n", since - climbs, double(has(kMost)), double(before));
        check(has(kMost) > before && life().m_life == life().m_most, "behind it Samus gets through the tunnel to the missile tank, unhurt, and it is hers");
        return true;
    }},
};

void each_step() {}
const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("glowfly-in-play", 4500, 13); }
