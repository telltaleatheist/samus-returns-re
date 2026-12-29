// The game itself, without a window, with the sign for a Metroid nearby: at the first Metroid's place and at the first Gamma's of Area 2 it shows none far away, pulses and beeps as Samus comes near, faster and louder the nearer she is,
// is red in the fight and has the map show the Metroid. It is off while a script has it so, and once the only Metroid of the level is dead, and no longer beeps then. She is put where she is to be, and the Metroid is killed.
#include "used_in_play.h"

#include "game/menus/metroid_radar.h"
#include "game/sound/game_sounds.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace {

int beeps = 0, end_beeps = 0, slow = 0;               // those heard, and in the farther place
float loudest = 0, quiet = 0;
const MetroidRadar& radar() { return menu().m_radar; }
Scenario& level() { return *static_cast<Scenario*>(game_entities().m_scenario); }
CSpawnGroupComponent* group(const char* name) {
    for (const auto& each : level().m_metroid_groups)
        if (each.get() && each.get()->entity->name == StringId(name)) return each.get();
    return nullptr;
}
CBossAIComponent* metroid_of(const char* name) {
    const CSpawnGroupComponent* const its = group(name);
    for (const EntityHandle& each : its ? its->m_made : std::vector<EntityHandle>{})
        if (CEntity* const one = each.get())
            if (auto* const ai = dynamic_cast<CBossAIComponent*>(one->way(Way::kAI))) return ai;
    return nullptr;
}
bool kept(const std::string& name) {
    bool its = false;
    g_game->m_board.get(section_of_level(), StringId(name.c_str()), &its);
    return its;
}
void say(const char* what) { std::printf("  %s: shows %d, near %.3f, %d beeps, the loudest %.2f, she is at %.0f %.0f\n", what, radar().shows(), double(radar().nearness()), beeps, double(loudest), double(at().x), double(at().y)); }

// How it is after a second at that place, and what was heard in the next one.
bool listens(uint32_t since, Vector3 place, const char* what) {
    if (since == 0) put(place);
    if (since == 60) beeps = 0, loudest = 0;
    if (since == 120) say(what), save(what);
    return since == 120;
}

const std::vector<Part> kParts = {
    {"far from the first", 200, [](uint32_t since) {
        if (!listens(since, at(), "far")) return false;
        check(level().m_metroid_groups.size() == 1 && group("SG_Alpha_001") && radar().shows() == MetroidRadar::kNone && radar().nearness() == 0 && beeps == 0, "it knows of the level's one Metroid, which is far away: it shows none and is silent");
        return true;
    }},
    {"nearer", 200, [](uint32_t since) {
        if (!listens(since, {900, -10000, 0}, "nearer")) return false;
        slow = beeps, quiet = loudest;
        check(radar().shows() == MetroidRadar::kNear && radar().nearness() < 0.35f && beeps >= 1, "within three squares of its place it pulses and beeps");
        return true;
    }},
    {"near", 200, [](uint32_t since) {
        if (!listens(since, {-4900, -10000, 0}, "near")) return false;
        check(radar().shows() == MetroidRadar::kNear && radar().nearness() > 0.8f && beeps > slow && loudest > quiet + 0.4f && !kept("entity_SG_Alpha_001_discovered"), "nearer it does so faster and louder, though the Metroid isn't there yet");
        return true;
    }},
    {"by a script", 400, [](uint32_t since) {
        if (since == 0) script::call("Game.MetroidRadarForceStateOnBegin", {0, -1.0f, false, false}), look_for_metroids(true);
        if (since == 60) beeps = 0;
        if (since == 120) check(radar().shows() == MetroidRadar::kNone && beeps == 0, "a script has it off");
        if (since == 120) script::call("Game.MetroidRadarForceStateOnEnd"), look_for_metroids(true);
        if (since == 180) check(radar().shows() == MetroidRadar::kNear && beeps > 0, "and on again");
        if (since == 180) script::call("Game.EnableMetroidRadarSound", {false});
        if (since == 200) beeps = 0;
        if (since == 260) check(radar().shows() == MetroidRadar::kNear && beeps == 0, "another has it silent"), script::call("Game.EnableMetroidRadarSound", {true});
        return since == 260;
    }},
    {"fight", 900, [](uint32_t since) {
        if (since == 0) put(one_called("TG_Intro_Alpha")->place.place()), end_beeps = 0;
        const CBossAIComponent* const its = metroid_of("SG_Alpha_001");
        static uint32_t met = 0;
        if (!met && its && its->m_target_inside && radar().shows() == MetroidRadar::kMet) met = since;
        if (!met || since < met + 60) return false;
        say("fight"), save("fight");
        check(end_beeps == 1 && kept("entity_SG_Alpha_001_discovered") && radar().shows() == MetroidRadar::kMet, "in its fight it is red after one last sound, and the map knows of the Metroid");
        return true;
    }},
    {"dead", 2500, [](uint32_t since) {
        CBossAIComponent* const its = metroid_of("SG_Alpha_001");
        if (its && since % 30 == 0 && !life_of(*its->entity)->is_dead()) {
            Hit hit;
            hit.m_damage = 100, hit.m_kinds = kMissile, hit.m_by = &who();
            hit.m_touched = dynamic_cast<CCollisionComponent*>(its->entity->way(Way::kCollision))->find_kind(StringId("core"));
            life_of(*its->entity)->hit(hit);
        }
        static uint32_t done = 0;
        if (!done && since > 300 && !its && menu().m_state == CIngameMenu::kPlay && !dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored()) done = since;
        if (done && since == done + 60) beeps = 0;
        if (!done || since < done + 180) return false;
        say("none left"), save("none_left");
        check(radar().shows() == MetroidRadar::kNone && beeps == 0, "with none left in the level it is off, where the Metroid was");
        return true;
    }},
    {"to the first Gamma's level", 1500, [](uint32_t since) {
        if (since == 5) g_game->ask_for_scenario(String("c10_samus"), String("s025_area2b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        return since > 200 && !g_game->m_scenario_is_loading && *g_game->m_scenario.c_str() && std::string("s025_area2b") == g_game->m_scenario.c_str();
    }},
    {"near the Gamma", 200, [](uint32_t since) {
        if (!listens(since, {-7250, -4300, 0}, "gamma")) return false;
        check(radar().shows() == MetroidRadar::kNear && radar().nearness() > 0.1f && radar().nearness() < 0.6f && beeps >= 2, "it pulses and beeps near the first Gamma of Area 2");
        return true;
    }},
    {"with the Gamma", 1500, [](uint32_t since) {
        if (since == 0) put({-6027, -4300, 0}), end_beeps = 0, static_cast<CPlayerLifeComponent&>(life()).set_most(999);   // else its first blow kills her
        if (since == 60) put({-5300, -4400, 0});
        static uint32_t met = 0;
        const CBossAIComponent* const its = metroid_of("SG_Gamma_001");
        if (radar().shows() != MetroidRadar::kMet || !its || !its->m_fights || menu().m_state != CIngameMenu::kPlay) met = since;   // it has an introduction first, in the dark
        if (since < met + 90) return false;
        say("gamma's fight"), save("gamma_fight");
        check(end_beeps == 1 && metroid_of("SG_Gamma_001") && kept("entity_SG_Gamma_001_discovered"), "and is red in its fight");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() {
    on_sound_asked = [](const sound::Effect& what, const Vector3*, float, float) {
        const bool ends = what.file == StringId("generic/metroid_alarm_end.wav");
        end_beeps += ends;
        if (what.file == StringId("generic/metroid_alarm.wav")) ++beeps, loudest = std::max(loudest, what.volume);
    };
    return play("metroid-radar", 8000, 11);
}
