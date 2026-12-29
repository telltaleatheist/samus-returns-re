// The game itself, without a window, with the lightning that the first Gamma Metroid of Area 2 has for Samus. It is told which attack to use, one after the other: its discharge downward and a pulse
// from the air, its mines, and on the ground its discharge and a pulse. She stands where each can reach her.
#include <cmath>
#include <set>

#include "gamma_in_play.h"

#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shared_effects.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_electric_pulse.h"

namespace {

const CAttack* attack_of(const Gamma& it) { return dynamic_cast<CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }
void only(const Gamma& it, const char* attack) { it.ai->m_forced_attack = StringId(attack), it.ai->m_forced_preset = 0; }

// One attack from when it is asked for until it is over, and what was seen of it meanwhile.
struct Seen {
    uint32_t began = 0, for_steps = 0, mouth = 0, shell = 0, fangs = 0;
    float before = 0, least = 0;
    std::string picture;
    // Whether it is over.
    bool step(uint32_t since, const Gamma& it, const CAttack& which, const char* name) {
        if (since == 0) *this = {}, is_well(), only(it, name);
        const bool now = attack_of(it) == &which;
        if (now && !began) began = since + 1, before = least = energy();
        if (!began) return false;
        if (!now) return true;
        ++for_steps;
        least = std::min(least, energy());
        mouth += it.ai->m_mouth_tag != nullptr, shell += it.ai->m_shell_tag != nullptr;
        auto* const effects = dynamic_cast<CFXComponent*>(it.own->way(Way::kFX));
        const HeldEffect* const fang = effects ? effects->effect(StringId("lightningfangc")) : nullptr;
        fangs += fang && fang->m_object.m_on;
        if (for_steps % 10 == 0 && for_steps < 130) save("gamma_" + std::string(name) + "_" + std::to_string(for_steps));
        return false;
    }
    void say() const {
        std::printf("  %u steps, lightning in its mouth for %u (shown for %u) and on its shell for %u; it took %.0f\n", for_steps, mouth, fangs, shell, double(before - least));
    }
};
Seen seen;

// The pulse that is out, from its first step to its last.
struct Pulse {
    uint32_t steps = 0, shaken = 0;
    float shaken_by = 0;
    float widest = 0, grew_at = 0, before = 0, least = 0;
    bool step(const Gamma& it) {
        const CCameraComponent& camera = *game_camera(game_entities());
        for (const CCameraFX* const each : camera.m_shakes)
            if (each->id == StringId("GAMMA_PULSE")) {
                const Vector3 stands = camera.m_camera->m_object.place(), would = camera.position();
                ++shaken, shaken_by = std::max(shaken_by, std::hypot(stands.x - would.x, stands.y - would.y)), save("gamma_shakes_" + std::to_string(shaken));
            }
        const CEntity* const out = it.ai->m_pulse_out.get();
        if (!out) return steps > 0;
        auto* const its = dynamic_cast<CGammaElectricPulse*>(const_cast<CEntity*>(out)->part(StringId("ELECTRICPULSE")));
        if (!its) return false;
        if (++steps == 1) before = least = energy();
        least = std::min(least, energy());
        if (its->m_model) {
            const float wide = its->m_model->m_object.m_place.scale().x;
            if (wide > 0 && grew_at == 0) grew_at = its->m_for;
            widest = std::max(widest, wide);
            if (wide > 0.3f) save("gamma_pulse_" + std::to_string(steps));
        }
        return false;
    }
};
Pulse pulse;

// The aimed ones ask for a Samus who has made Space Jumps for some seconds, which she can't yet: here none is as good as five.
bool aims(uint32_t since, const CGammaElectricDischargeTargetedAttack& which, const char* name) {
    static uint32_t looked = 0;
    static float turned = 0;
    if (since == 0) looked = 0, turned = 0;
    const Gamma it = gamma();
    const_cast<CCharClassGammaAIComponent&>(it.ai->settings()).m_spins_for = 0;
    const bool over = seen.step(since, it, which, name);
    looked += which.m_looks;
    if (const auto* const neck = dynamic_cast<const CLookAtPosControl*>(animation_of(*it.own)->m_tree->control(StringId("neck")))) turned = std::max(turned, neck->m_control->m04);
    if (!over) return false;
    seen.say();
    std::printf("  its neck was told to turn to her for %u steps, and did with a share of %.2f\n", looked, double(turned));
    check(looked > 0 && turned == 1.0f, "its neck turns to where she is");
    check(!which.m_looks, "and no longer once it is over");
    return true;
}

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) {
        if (!goes_to_it(since)) return false;
        life_of(her())->m_most = 599, is_well();     // or the first would be her death
        return true;
    }},
    {"it discharges from the air", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        if (!seen.step(since, it, it.ai->m_discharge_air, "DISCHARGEAIR")) return false;
        seen.say();
        check(seen.mouth > 0 && seen.fangs > 0, "there is lightning in its mouth");
        check(seen.before - seen.least > 0, "its lightning reaches her");
        return true;
    }},
    {"a pulse from the air", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) pulse = {};
        const bool gone = pulse.step(it);
        static bool over;
        if (since == 0) over = false;
        over |= seen.step(over ? 1 : since, it, it.ai->m_pulse_air, "PULSEAIR");
        if (!gone) return false;
        seen.say();
        std::printf("  the pulse was out for %u steps, grew from %.2f seconds on to %.2f and took %.0f\n", pulse.steps, double(pulse.grew_at), double(pulse.widest), double(pulse.before - pulse.least));
        std::printf("  the camera shook for %u steps, by up to %.1f\n", pulse.shaken, double(pulse.shaken_by));
        check(pulse.shaken > 0 && pulse.shaken_by > 1, "the camera shakes as it comes");
        check(pulse.widest == 1.0f, "it leaves a pulse, which grows to all of its size and is gone");
        check(pulse.before - pulse.least > 0, "it reaches her");
        return true;
    }},
    {"it lands", 900, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) is_well(), only(it, "LANDING");
        return !(it.moves->is_flying() || it.moves->in_air || action_has(*it.own, "Landing") || it.ai->m_path.lines() == 0);
    }},
    {"it discharges on the ground", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        if (!seen.step(since, it, it.ai->m_discharge, "DISCHARGE")) return false;
        seen.say();
        check(seen.mouth > 0 && seen.fangs > 0, "there is lightning in its mouth");
        check(seen.before - seen.least > 0, "its lightning reaches her");
        return true;
    }},
    {"a pulse on the ground", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        static bool over;
        if (since == 0) pulse = {}, over = false;
        const bool gone = pulse.step(it);
        over |= seen.step(over ? 1 : since, it, it.ai->m_pulse, "PULSE");
        if (!gone) return false;
        seen.say();
        std::printf("  the pulse was out for %u steps and took %.0f\n", pulse.steps, double(pulse.before - pulse.least));
        check(pulse.widest == 1.0f && pulse.before - pulse.least > 0, "it leaves a pulse on the ground too, which reaches her");
        return true;
    }},
    {"it aims at her from the ground", 1500, [](uint32_t since) { return aims(since, gamma().ai->m_aimed_discharge, "DISCHARGETARGETED"); }},
    {"it takes off", 900, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) is_well(), only(it, "TAKEOFF");
        return it.moves->is_flying() && !action_has(*it.own, "TakeOff") && attack_of(it) == nullptr;
    }},
    {"mines", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        static uint32_t most = 0, over_floor = 0;
        if (since == 0) most = over_floor = 0;
        most = std::max(most, it.ai->m_mines_left), over_floor += it.ai->m_target_over_floor;
        const bool over = seen.step(since, it, it.ai->m_mines_attack, "MINES");
        if (!over) return false;
        seen.say();
        std::printf("  it left %u mines\n", most);
        check(over_floor > 0 && most > 1, "she is over one of the arena's floors, and it leaves mines as it flies about");
        return true;
    }},
    {"its giant mine, as if it were an evolved one", 3000, [](uint32_t since) {
        const Gamma it = gamma();
        static uint32_t electric = 0;
        static bool was_out = false, was_down = false;
        if (since == 0) electric = 0, was_out = was_down = false;
        const CEntity* const mine = it.ai->m_giant_mine.get();
        const auto* const falls = mine ? dynamic_cast<const CAlphaGiantElectricMineMovement*>(mine->way(Way::kMovement)) : nullptr;
        was_out |= falls != nullptr, was_down |= falls && falls->m_is_down;
        electric += shared_effects().m_electric_ground.m_count > 0;
        static bool over;
        if (since == 0) over = false;
        over |= seen.step(over ? 1 : since, it, it.ai->m_giant_mine_attack, "GIANTMINE");
        if (!over || mine || !was_out) return false;
        std::printf("  the ground was electric for %u steps\n", electric);
        check(was_down && electric > 0 && !shared_effects().m_electric_ground.m_taken, "it falls to the ground, which is electric for a moment");
        return true;
    }},
    {"it aims at her from the air", 1500, [](uint32_t since) { return aims(since, gamma().ai->m_aimed_discharge_air, "D_AIR_TARGETED"); }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    static_cast<void>(&doors_are);
    return play(9000, 15);
}
