// The game itself, without a window, in Area 6: Samus chooses the Phase Drift by a gamepad and has it on and off by its button; held, that ends all that she has on. Meanwhile a crawling creature and the spit of another go slowly, and so does an effect; what is heard is lower, which
// is read from the voices, as nothing is played aloud; blocks that give way under her hold for a time; and her Aeion runs out. The test gives her the ability, puts her where things are, and keeps her energy
// and, but for one look at it, her Aeion. With MSR_PICTURES, a folder, pictures are saved there.
#include "used_in_play.h"

#include "game/graphics/effect_in_pass.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/hud.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/phase_drift.h"
#include "game/world/projectile_movement.h"
#include "game/world/special_energy_component.h"

struct msr::sound::SoundPlayerLook {
    static float pitch_of(const SoundPlayer& player, SoundId sound) {
        const SoundPlayer::Handle* const its = player.find(sound);
        return its && its->sound && its->sound->voice >= 0 ? player.m_voices[size_t(its->sound->voice)].heard_pitch : -1;
    }
};

namespace {

constexpr const char* kLevel = "s065_area6b";
constexpr Vector2 kCrawls{-9400, -5990}, kSpits{-7300, -5200}, kBlocks{-2750, 3626.6f};   // the last: where she is as she stands on them
constexpr Vector3 kBelow{-8850, -6400, 0};

void press(const std::string& control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
void tap(const std::string& control, uint32_t since, uint32_t from) {
    if (since == from || since == from + 4) press(control, since == from);
}

CAbilityComponent& abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
CAbilityPhaseDisplacement& drift() { return *dynamic_cast<CAbilityPhaseDisplacement*>(abilities().ability(StringId("PhaseDisplacement"))); }
CSpecialEnergyComponent& aeion() { return *aeion_of(who()); }
void is_well() { life().set_life(life().most(), false), aeion().set_amount(aeion().m_most); }

// Her part has it on or off a moment after its button was pressed.
bool turns(bool on, uint32_t since) {
    tap("a", since, 5);
    if (since < 25) return false;
    check(drift().is_on() == on && (g_time_speed < 1) == on, on ? "its button turns it on, and time goes slowly" : "and off again, and time goes as before");
    return true;
}

CEntity* nearest(const char* actor, Vector2 to, float within) {
    CEntity* its = nullptr;
    for (CEntity* const each : game_entities().m_stepped.m_entities) {
        if (!each || !each->on || each->is_going || !each->actor_class || each->actor_class->name != StringId(actor)) continue;
        if (const float off = std::hypot(each->place.place().x - to.x, each->place.place().y - to.y); off < within) its = each, within = off;
    }
    return its;
}

const CSprite& cancel_cross() { return *hud_in_play()->m_cancel_signs[0].get(); }
bool hums() { return sounds_heard_of(StringId("generic/cancelpowers_hum.wav")) != 0; }

// Held, the button ends all that she has on, with a red cross between the abilities that grows meanwhile.
bool holds(uint32_t since) {
    constexpr uint32_t kFrom = 5, kHalf = kFrom + 24, kOver = kFrom + 45;
    if (since == kFrom) press("a", true);
    if (since == kHalf) {
        std::printf("  after 24 steps: %s\n", cancel_cross().m_picture_name.c_str());
        check(cancel_cross().m_own.m_enabled && hums() && std::string(cancel_cross().m_picture_name.c_str()) == "Cancel07", "as the button is held a red cross grows between her abilities, with a hum");
        save("cancels");
    }
    if (since < kOver) return false;
    press("a", false);
    check(!cancel_cross().m_own.m_enabled && !hums(), "and is gone once it is whole");
    return true;
}

// How far the crawling creature goes in a second.
float crawls(uint32_t since) {
    static EntityHandle its;
    static Vector3 from;
    if (since == 0) its = EntityHandle(nearest("ramulkenstronger", kCrawls, 1500)), from = its.get() ? its.get()->place.place() : Vector3{0, 0, 0};
    const Vector3 now = its.get() ? its.get()->place.place() : from;
    return std::hypot(now.x - from.x, now.y - from.y);
}

// She stands before the hornoad until it spits, and presses the button while the spit flies.
bool spits(uint32_t since) {
    static EntityHandle its;
    static Vector3 before;
    static uint32_t seen = 0;
    static float usual = 0;
    if (since == 0) put({kSpits.x - 550, kSpits.y + 100, 0});
    if (!seen) {
        if (const CEntity* const hornoad = nearest("hornoadstronger", kSpits, 1500); hornoad && since % 40 == 0) {
            const Vector3 there = hornoad->place.place();
            if (const float off = at().x - there.x; std::fabs(off) < 350 || std::fabs(off) > 700 || std::fabs(at().y - there.y) > 150) put({there.x - 550, there.y + 60, 0});
        }
        for (CEntity* const each : game_entities().m_stepped.m_entities)
            if (each && each->on && !each->is_going && dynamic_cast<CProjectileMovement*>(each->way(Way::kMovement)) && std::hypot(each->place.place().x - at().x, each->place.place().y - at().y) < 1000)
                its = EntityHandle(each), before = each->place.place(), seen = since, press("a", true);
        return false;
    }
    if (since == seen + 3) press("a", false);
    if (!its.get()) return check(false, "the spit still flies"), true;
    const Vector3 now = its.get()->place.place();
    const float went = std::hypot(now.x - before.x, now.y - before.y);
    before = now;
    if (g_time_speed == 1) return usual = went, false;
    static int slowly = 0;
    if (++slowly < 4) return false;
    std::printf("  it flew %.1f in a step, and now %.1f\n", double(usual), double(went));
    save("spit");
    check(went > 0 && went / usual < 0.4f, "a hornoad's spit flies slowly from the moment that time does");
    return true;
}

// How many steps an effect lasts that somebody who is slowed leaves; 0 while it goes on.
uint32_t lasts(uint32_t since) {
    static HeldEffect* its = nullptr;
    if (since == 0) its = shared_effects().fire(StringId("system/fx/generic/energyblock.bcptl"), at(), {0, 0, 0}, -1.0f, {1, 1, 1});
    if (!its) return check(false, "the effect is there"), 1;
    return since > 1 && !(its->m_object.m_on && its->m_object.is_alive()) ? since : 0;
}

float crawled = 0;
uint32_t hummed = 0;
uint32_t lasted = 0;

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_SaveStation001"), StringId("samus"), 0, String(""), String(""));
        if (since < 200 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str()) return false;
        for (const char* const each : {"ScanningPulse", "PhaseDisplacement"}) abilities().unlock_ability(each, true);
        abilities().choose_any();
        put(kBelow);
        return true;
    }},
    {"she comes out of the station", 300, [](uint32_t since) { return since > 10 && drift().state() == CAbility::kReady; }},
    {"she chooses", 100, [](uint32_t since) {
        tap("down", since, 5);
        if (since < 15) return false;
        check(abilities().m_chosen == &drift(), "down on the directional pad chooses it");
        return true;
    }},
    {"held", 100, holds},
    {"a creature", 200, [](uint32_t since) {
        crawled = crawls(since);
        if (since < 30) return false;
        save("before");
        check(crawled > 100, "a stronger ramulken crawls");
        return true;
    }},
    {"on", 100, [](uint32_t since) { return is_well(), turns(true, since); }},
    {"it is slow", 200, [](uint32_t since) {
        is_well();
        const float now = crawls(since);
        if (since == 16) save("slow");
        if (since < 30) return false;
        std::printf("  %.1f in a second, and then %.1f\n", double(crawled), double(now));
        check(now > 0 && std::fabs(now / crawled - g_time_speed) < 0.05f && g_drawer->m_speed == g_time_speed, "now it crawls as slowly as time goes");
        return true;
    }},
    {"what is heard", 60, [](uint32_t since) {
        static sound::SoundId its = 0;
        is_well();
        if (since == 0) its = begin_sound({.file = StringId("actors/samus/ener_timeloop.wav"), .limited_as = StringId("the test's own"), .volume = 0.5f, .pitch = 0.9f, .repeats = true});
        if (since < 5) return false;
        const float mine = sound::SoundPlayerLook::pitch_of(*g_sounds, its), hers = sound::SoundPlayerLook::pitch_of(*g_sounds, drift().m_hum);
        std::printf("  the voices' pitches: %.3f and %.3f\n", double(mine), double(hers));
        check(std::fabs(mine - 0.63f) < 1e-4f && std::fabs(hers - 0.7f) < 1e-4f, "all sounds are lower, by three tenths, and the ability has one of its own");
        stop_sound(its);
        return true;
    }},
    {"an effect", 900, [](uint32_t since) {
        is_well();
        const uint32_t now = lasts(since);
        if (now) lasted = now;
        return now > 0;
    }},
    {"beside the blocks", 200, [](uint32_t since) {
        is_well();
        if (since == 0) put({kBlocks.x - 350, kBlocks.y, 0});
        return since > 90;
    }},
    {"blocks", 300, [](uint32_t since) {
        static uint32_t held = 0;
        is_well();
        if (since == 0) who().put_at({kBlocks.x, kBlocks.y + 40, 0});
        if (since == 16) save("blocks");
        if (at().y > kBlocks.y - 1) return held = since, false;
        std::printf("  they hold for %u steps\n", held);
        check(held > 10 && held < 30, "blocks that give way hold for half a second under her");
        return true;
    }},
    {"off", 100, [](uint32_t since) { return is_well(), turns(false, since); }},
    {"an effect as ever", 300, [](uint32_t since) {
        const uint32_t now = lasts(since);
        if (!now) return false;
        std::printf("  it lasts for %u steps, and slowly for %u\n", now, lasted);
        check(lasted > now * 3, "and an effect lasts longer");
        return true;
    }},
    {"the blocks as ever", 300, [](uint32_t since) {
        if (since == 0) who().put_at({kBlocks.x, kBlocks.y + 40, 0});
        if (at().y > kBlocks.y - 40 && since < 60) return false;
        std::printf("  now she is through them after %u\n", since);
        check(since < 10, "without it she falls through them as if there were none");
        return true;
    }},
    {"spit", 1500, [](uint32_t since) { return is_well(), spits(since); }},
    {"no Aeion", 900, [](uint32_t since) {
        static float before = 0;
        if (since == 0) before = aeion().m_amount;
        if (since == 30) std::printf("  a second costs %.0f\n", double(before - aeion().m_amount)), check(aeion().m_amount < before - 10, "it costs Aeion for as long as it is on");
        if (drift().is_on()) return false;
        std::printf("  %.0f last for %u steps\n", double(before), since);
        check(aeion().m_amount < 1 && g_time_speed == 1, "and without Aeion it ends");
        return true;
    }},
    {"held as a message comes", 100, [](uint32_t since) {
        constexpr uint32_t kFrom = 5, kComes = kFrom + 24;
        if (since == kFrom) press("a", true);
        if (since == kComes) check(hums() && script::call("GUI.LaunchMessage", {"Test", "", ""}), "a message comes as the button is held");
        if (since > kComes && since < kComes + 30) hummed += hums();
        if (since == kComes + 30) check(hummed == 0 && g_menus->m_pauses_game, "and while the game waits for it the hum is silent: " + std::to_string(hummed) + " steps"), press("a", false);
        if (since == kComes + 32) const_cast<CIngameMenu&>(menu()).m_message.close();
        return since > kComes + 40;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("phase-drift", 8000, 17); }
