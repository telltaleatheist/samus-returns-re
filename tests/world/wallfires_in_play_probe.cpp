// The game itself, without a window, in the third level of Area 2, with two of its wallfires. A plain one, whose flame goes over the ground: it opens, smokes and burns every seven
// seconds, is heard, and hurts Samus only while it burns; beams do nothing to its armor, missiles destroy it. And a black one before the door to the Varia Suit, over her head:
// its shield keeps off whatever comes until it is hot through, glows by its heat, and is as before once it has cooled. The hits on both are made up but for the beam's on the plain one.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_shield.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/fx_component.h"
#include "game/world/wallfire_ai.h"

namespace {

constexpr const char* kLevel = "s025_area2b";
constexpr Vector3 kPlain{-11200, -1150, 0}, kBeforePlain{-11450, -1100, 0}, kBlack{-4300, -200, 0}, kBelowBlack{-4600, -200, 0};
constexpr float kSecond = 30;                        // steps

bool is_in_level() { return std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }

struct Wallfire {
    CEntity* own = nullptr;
    CWallfireFlameAIComponent* ai = nullptr;
    explicit operator bool() const { return own != nullptr; }
    CLifeComponent& life() const { return *life_of(*own); }
    bool plays(const char* action) const { return actions_of(*own) == action; }
    bool fire_shows() const {
        const HeldEffect* const its = dynamic_cast<CFXComponent&>(*own->way(Way::kFX)).effect(StringId("flamethrower"));
        return its && its->m_object.m_on && its->m_object.particles()->m_emits;
    }
    HitResult hit(uint32_t kinds, float damage, float heat = 0, float share = 0) const {
        Hit one{};
        one.m_by = &who(), one.m_kinds = kinds, one.m_damage = damage, one.m6C = heat, one.m70 = share;
        return life().hit(one);
    }
};
Wallfire wallfire_at(const Vector3& place) {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (auto* const its = dynamic_cast<CWallfireFlameAIComponent*>(one->way(Way::kAI)); its && !one->is_going)
            if (const Vector3 at = one->place.place(); std::hypot(at.x - place.x, at.y - place.y) < 60) return {one, its};
    return {};
}
void shoot(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[3][0]), on);
    SDL_UpdateJoysticks();
}
void mend() { life().set_life(life().m_most, false); }

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since <= 60 || !is_in_level()) return false;
        script::call("Game.SetItemAmount", {"Samus", "ITEM_VARIA_SUIT", 1.0f});   // it is hot there
        return true;
    }},
    {"it burns", 700, [](uint32_t since) {
        static std::string order;                    // its actions, one after another
        static uint32_t opened = 0, again = 0, burns = 0, over = 0, hurt = 0;
        static bool too_early = false, heard = false, is_seen = false, stays_away = true;
        static float energy = 0;
        if (since % 60 == 0) put(kBeforePlain);      // its fire throws her
        const Wallfire it = wallfire_at(kPlain);
        if (!it) return false;
        const std::string now = actions_of(*it.own);
        if (order.empty() ? now == "attackflameopen" : !order.ends_with(" " + now)) {
            order += " " + now;
            if (now == "attackflameopen") (opened ? again : opened) = since;
            if (now == "attackflame" && !burns) burns = since;
            if (now == "attackflameend") over = over ? over : since;
        }
        if (life().m_life < energy) hurt = hurt ? hurt : since, too_early |= it.ai->m_flame.m_phase != CWallfireFlameAttack::Phase::kBurns;
        if (since == burns + 30) is_seen = burns && it.fire_shows();
        if (now == "attackflameopen" || now == "relaxclosed") stays_away &= !it.fire_shows();
        heard |= burns && sounds_heard_of(StringId("actors/wallfire/wallfire_flamethrower.wav")) > 0;
        mend(), energy = life().m_life;
        if (burns && since == burns + 30) save("wallfire_burns");
        if (!again) return false;
        std::printf("  opened at %u, burns at %u, for %u steps, again at %u, she is hurt at %u;%s\n", opened, burns, over - burns, again, hurt, order.c_str());
        check(order.starts_with(" attackflameopen attackflamepreparation attackflameinit attackflame attackflameend attackflameclose relaxclosed"), "it opens, smokes, burns and closes");
        check(!it.ai->m_is_short && std::abs(float(over - burns) - 3 * kSecond) < 5, "with room before it its flame is the long one, for three seconds");
        check(std::abs(float(again - opened) - 7 * kSecond) < 15, "the next comes seven seconds after it");
        check(hurt > burns && !too_early, "it hurts her, and only while it burns");
        check(is_seen && stays_away, "its fire is seen then, and at no other time");
        check(heard, "and is heard");
        return true;
    }},
    {"her beam", 200, [](uint32_t since) {
        static float before = 0;
        static bool bumped = false;
        const Wallfire it = wallfire_at(kPlain);
        if (!it) return check(false, "it is there"), true;
        mend();
        if (since % 60 == 0) put(kBeforePlain);
        if (!since) before = it.life().life();
        shoot(since % 16 < 8 && since < 120);
        bool yes = false;
        it.ai->m_values.get(CAIComponent::section(), StringId("bImpacted"), &yes), bumped |= yes;
        if (since < 130) return false;
        shoot(false);
        check(bumped && it.life().life() == before, "her beam meets it and does it no harm");
        return true;
    }},
    {"missiles", 300, [](uint32_t since) {
        static float before = 0;
        static bool dies = false;
        const Wallfire it = wallfire_at(kPlain);
        mend();
        if (it && !since) {
            before = it.life().life();
            check(it.hit(kMissile, 100) == HitResult::kHurt && it.life().life() < before, "a missile hurts it");
        }
        if (it && since % 10 == 5 && !it.life().is_dead()) it.hit(kMissile, 100);
        if (it && it.life().is_dead()) dies |= it.plays("deathopen"), save("wallfire_dies");
        if (it) return false;
        check(dies, "and more of them destroy it, by the action for it");
        return true;
    }},
    {"the black one", 700, [](uint32_t since) {
        static uint32_t began = 0, through = 0, cold = 0;
        static float whole = 0;
        static bool closed = false, glows = false;
        if (!since) put(kBelowBlack);
        const Wallfire it = wallfire_at(kBlack);
        mend();
        if (!it || since < 120) return false;        // the camera gets there
        CEnemyShieldComponent* const shield = shield_of(*it.own);
        if (!began) {
            began = since, whole = it.life().life();
            check(dynamic_cast<CWallfireFlameBlackAIComponent*>(it.ai) && shield, "it has a shield");
            check(it.hit(kPowerBeam, 50) == HitResult::kNoHarm && it.hit(kMissile, 100) == HitResult::kNoHarm && it.life().life() == whole && shield->m_heat == 0, "which keeps off beams and missiles, and stays cold");
            return false;
        }
        const uint32_t step = since - began;
        if (!through && step % 5 == 0) {             // shots that heat it: a third at a time
            const HitResult answer = it.hit(kWeaponBoost, 10, 1, 0.34f);
            if (step == 10) glows = shield->m_heat > 0.5f;
            if (answer == HitResult::kNoHarm) closed = it.life().life() == whole;
            else through = since, check(closed && answer == HitResult::kHurt && shield->m_is_through && it.life().life() < whole, "hot through, it lets a shot in");
        }
        if (step == 16) save("wallfire_shield_hot");
        if (!through) return false;
        if (shield->m_heat > 0) return false;
        if (!cold) cold = since;
        const float now = it.life().life();
        std::printf("  through at %u, cold at %u, %.2f a second, life %.0f of %.0f\n", through - began, cold - began, double(CTunableEnemyShield::s_tunable.heat_recovered_per_second), double(now), double(whole));
        check(glows && std::abs(float(cold - through) - kSecond / CTunableEnemyShield::s_tunable.heat_recovered_per_second) < 5, "it glows meanwhile, and cools as fast as the game's file has it");
        check(it.hit(kPowerBeam, 50) == HitResult::kNoHarm && it.life().life() == now, "and keeps her shots off again");
        return true;
    }},
    {"its fire", 500, [](uint32_t since) {
        static float energy = 0;
        static uint32_t burns = 0, hurt = 0;
        const Wallfire it = wallfire_at(kBlack);
        if (!it) return check(false, "it is there"), true;
        if (!burns && it.plays("attackflame")) burns = since;
        if (burns && since == burns + 20) save("wallfire_black_burns"), energy = life().m_life, who().put_at({kBelowBlack.x, kBlack.y, 0});   // up before it
        if (!burns || since <= burns + 20) return mend(), false;
        if (life().m_life < energy) hurt = since;
        if (!hurt && since < burns + 40) return false;
        check(hurt, "its fire goes over her head, and hurts her when she comes up to it");
        return true;
    }},
};

// The other creatures there would hurt her too.
void each_step() {
    if (!is_in_level()) return;
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (CComponent* const ai = one->way(Way::kAI); ai && one->on && !dynamic_cast<CWallfireFlameAIComponent*>(ai)) one->turn(false);
}
const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("wallfires-in-play", 3800, 16); }
