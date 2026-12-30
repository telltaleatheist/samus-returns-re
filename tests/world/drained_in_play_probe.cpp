// The game itself, without a window, with two of the Metroids of Area 10 that come at Samus at once. One takes hold of her as she stands: she panics, this first time alone, and can do nothing until that is over. Then
// it drains her while the other one circles over her; she walks and it comes with her. Nothing but a bomb harms it, and one that she lays as the ball makes it let go. The next one drains her without a panic. She dies of
// it, and as she goes on from the last save nothing holds her and no Metroid counts as one that is after her. The argument is what the random numbers begin with, and moves where she stands.
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/menus/ingame_menu.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/held_player.h"
#include "game/world/larva_ai.h"
#include "game/world/player_info.h"
#include "game/world/samus_model.h"

namespace {

const char* const kLevel = "s100_area10";
const std::vector<SDL_Scancode> kNone;
uint32_t first_number = 1;

struct Larva {
    CEntity* own = nullptr;
    CMetroidAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life && own->on; }
    Vector3 at() const { return own->place.place(); }
};

Larva larva(int number) {
    char name[24];
    std::snprintf(name, sizeof name, "SG_Larva_%03d", number);
    for (const CSpawnGroupComponent* const group : groups())
        if (group->entity->name == StringId(name))
            for (const CSpawnPointComponent* const each : group->m_points)
                if (CEntity* const one = each->m_last.get())
                    if (auto* const ai = dynamic_cast<CMetroidAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}
// The one that has hold of her, and the other.
Larva holding() { return holds_player() == larva(5).own ? larva(5) : holds_player() == larva(6).own ? larva(6) : Larva{}; }
Larva other() { return larva(holds_player() == larva(5).own ? 6 : 5); }

std::string plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
CPlayerInfo& kept() { return player_info(); }
float off(const Larva& it) { return std::hypot(it.at().x - here().x, it.at().y - here().y); }
void tells(const char* what) {
    std::printf("  %s: she %.0f %.0f %s energy %.0f, panics %d", what, double(here().x), double(here().y), plays(her()).c_str(), double(energy()), kept().m_panics);
    for (const int each : {5, 6})
        if (const Larva it = larva(each)) std::printf(", %d %.0f %.0f %s%s", each, double(it.at().x), double(it.at().y), plays(*it.own).c_str(), holds_player() == it.own ? " holds her" : "");
    std::printf(", after her %d\n", g_game->m_metroids_after_her);
}

CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
void has(float energy) { life_of(her())->m_most = 1099, life_of(her())->set_life(energy, false); }

HitResult hits(const Larva& it, uint32_t kinds) {
    Hit hit;
    hit.m_damage = 50, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("damage"));
    return it.life->hit(hit);
}

const Part kParts[] = {
    {"they come", 1500, [](uint32_t since) {
        press(kNone);
        if (since == 0) crt::seed_random(first_number), check(g_game->save(String("AProbe"), String(""), true, {}), "the game is saved");
        if (since < 60) return false;
        if (since == 60) {                           // between their spawn points
            const Vector3 one = thing("Larva_005")->place.place(), another = thing("Larva_006")->place.place();
            stands_at(her(), (one.x + another.x) / 2 - 80 + 40 * float(first_number), one.y);
        }
        has(1099);
        if (since % 30 == 0) tells("they come");
        return holds_player() != nullptr;
    }},
    {"she panics", 400, [](uint32_t since) {
        static float before = 0;
        static bool was_deaf = true, stays_well = true, others_off = true;
        if (since == 0) {
            tells("held");
            before = energy();
            check(kept().m_panics && plays(her()) == "larvapanic" && is_ignored(), "one takes hold of her where she stands: she panics, and her input is ignored");
        }
        press({kRight});
        if (since % 10 == 0) save("panic_" + std::to_string(1000 + since));
        if (since % 30 == 0) tells("panics");
        if (kept().m_panics) {
            was_deaf &= is_ignored() || since > 100, stays_well &= energy() == before;
            if (since > 40) others_off &= off(other()) > 100;
            return false;
        }
        tells("over");
        check(since > 60 && was_deaf && stays_well && !is_ignored(), "she loses nothing until that is over, and is heard again then");
        check(others_off && holding(), "the other one keeps off meanwhile");
        return true;
    }},
    {"it drains her", 300, [](uint32_t since) {
        static float before = 0, x = 0;
        static bool stays_there = true, circles = false;
        if (since == 0) before = energy(), x = here().x;
        press(since < 90 ? std::vector{x > here().x + 400 ? kLeft : first_number % 2 ? kRight : kLeft} : kNone);
        if (since % 15 == 0) save("drains_" + std::to_string(1000 + since)), tells("drains");
        if (!holding()) return since > 200;
        if (since > 20) stays_there &= off(holding()) < 160;
        circles |= other().ai->m_is_after_her && other().at().y > here().y + 180 && off(other()) < 450;
        if (since < 150) return false;
        std::printf("  lost %.0f in %u steps, went %.0f\n", double(before - energy()), since, double(here().x - x));
        check(energy() < before - 20 && plays(*holding().own).find("absorb") == 0 && stays_there && std::fabs(here().x - x) > 60, "it drains her, and comes with her as she walks");
        check(circles && g_game->m_metroids_after_her == 2, "the other one flies about over her meanwhile, and both count as after her");
        const float life = holding().life->life();
        const auto all_go_by = [&] { return hits(holding(), kMissile) == HitResult::kNoHarm && hits(holding(), kPowerBeam) == HitResult::kNoHarm && holding().life->life() == life; };
        check(all_go_by() && holds_player(), "missiles and beams do nothing to it");
        return true;
    }},
    {"a bomb frees her", 600, [](uint32_t since) {
        static bool was_taller = false;
        static uint32_t is_free = 0;
        if (since == 0) is_free = 0;
        if (energy() < 400) has(1099);
        if (is_free) {
            press(kNone);
            if (since % 6 == 0) save("free_" + std::to_string(1000 + since));
            if (since < is_free + 3) return false;
            check(was_taller, "the ball has a taller collider while it is held");
            return true;
        }
        const Larva it = holding();
        if (!it) {
            tells("free");
            check(is_ball() && !is_player_drained(), "a bomb that she lays as the ball makes it let go");
            check(plays(*larva(5).own) == "impact" || plays(*larva(6).own) == "impact", "it is thrown off");
            return is_free = since, press(kNone), false;
        }
        if (since % 15 == 0) save("ball_" + std::to_string(1000 + since)), tells("ball");
        press(!is_ball() ? since % 40 < 4 ? std::vector{kBall} : kNone : since % 30 < 3 ? std::vector{kFires} : kNone);
        if (is_ball()) {
            auto* const own = dynamic_cast<CCollisionComponent*>(her().way(Way::kCollision))->find(StringId("Character"));
            Collider* const now = movement().collider();
            if (now->m_name == StringId("CharacterAbsorbing") && !was_taller) {
                for (Collider* const each : {own, now}) {
                    each->find_bounds();
                    const auto& [least, most] = each->m_bounds;
                    std::printf("  %s %.1f %.1f to %.1f %.1f, layers %x\n", each->m_name.c_str(), double(least.x - here().x), double(least.y - here().y), double(most.x - here().x), double(most.y - here().y), unsigned(each->m_layers));
                }
                was_taller = now->m_bounds.most.y > own->m_bounds.most.y + 50;
            }
        }
        return false;
    }},
    {"another time", 900, [](uint32_t since) {
        static uint32_t held_at = 0;
        static bool panics = false;
        static float before = 0;
        if (since == 0) held_at = 0, panics = false;
        press(is_ball() && since % 40 < 4 ? std::vector{kUp} : kNone);
        if (!holds_player()) return held_at = 0, has(1099), false;
        if (!held_at) held_at = since, before = energy(), tells("held again");
        panics |= kept().m_panics || plays(her()) == "larvapanic";
        if (since < held_at + 30) return false;
        tells("drained");
        check(!panics && !is_ignored() && energy() < before, "the next time she doesn't panic, and is drained at once");
        return true;
    }},
    {"she dies of it", 1500, [](uint32_t since) {
        static uint32_t died = 0;
        press(kNone);
        if (since == 0) died = 0, has(60);
        if (since % 10 == 0 && !died) save("dies_" + std::to_string(1000 + since));
        if (!died) {
            if (!life_of(her())->is_dead()) return false;
            tells("dead");
            check(g_game->m_metroids_after_her > 0, "she dies of it, with one after her");
            return died = since, false;
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        if (life_of(her())->is_dead() || since < died + 170) return false;
        tells("again");
        check(!holds_player() && !is_player_drained() && !kept().m_panics && g_game->m_metroids_after_her == 0 && !is_ignored(), "she goes on from the last save, nothing holds her, and no Metroid counts as one that is after her");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 6000;
const int kChecks = 14;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_SG_Larva_001"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true)) {
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_SUPER_MISSILE_MAX", 20.0f},
                 {"ITEM_WEAPON_SUPER_MISSILE_CURRENT", 20.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f}, {"ITEM_WEAPON_ICE_BEAM", 1.0f}, {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
        dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->choose_model();   // an item alone doesn't change what she wears
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) {
        check(false, std::string(part.name) + ": it takes too long");
        tells("late");
    }
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(kSteps, kChecks);
}
