// The game itself, without a window, from Ridley's coming to the title. At each new stage the camera shows the drops that fly out of him, slowly, then goes back, his scene plays, and the fight goes on; after the third stage's the Baby is free and Samus has 200 energy more.
// His last blow leads through his death and his last scene to the credits, and those through the scene after them to the title. Of the test's three numbers the first does only that. In the second Samus dies in the second stage, in the third in the third one: "Continue" has her before his room again, he begins from the first,
// and the scenes that were seen are skipped with START. The fight's hits are the test's; his attacks have tests of their own.
#include "ridley_attacks_in_play.h"

#include "game/camera/camera_component.h"
#include "game/engine/credits_scenes.h"
#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/world/special_energy_component.h"

namespace {

bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
CreditsMode& credits() { return static_cast<CreditsMode&>(*g_game->find_mode(String("CREDITS"))); }
void push(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }
std::string camera_now() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera && camera->first() ? camera->first()->m_name.c_str() : "";
}

// The takes of a scene, by the numbers in their names: "ridley2: 10 20 30".
struct Seen {
    std::string scene, takes, last;
    void look() {
        if (!g_cutscenes.plays()) return;
        const std::string name = g_cutscenes.take().m_name.c_str();
        if (std::exchange(last, name) == name) return;
        const size_t from = name.find('/') + 1, number = name.find("/takes/") + 7;
        scene = name.substr(from, name.find('/', from) - from);
        takes += (takes.empty() ? "" : " ") + name.substr(number, name.find('/', number) - number);
    }
};

constexpr const char *kSecond = "10 20 30 40 50 60 70 80 90 110 100 115 120 130 140 150", *kThird = "10 20 30 40 50 60 70 80 90 100 110 120 140", *kLast = "10 20 30 40 50 60 70";

// The next stage, with its camera and its scene; `skips`: that is ended with START.
bool next_stage(uint32_t since, int stage, bool skips) {
    static Seen seen;
    static uint32_t slow = 0, shown = 0, began = 0, over = 0;
    static float farthest = 0, at_first = 0;
    static bool was_full = false;
    const Ridley it = ridley_now();
    const std::string name = "stage " + std::to_string(stage + 1);
    CSpecialEnergyComponent& aeion = *aeion_of_player();
    press(kNone);
    if (since == 0) {
        seen = {}, slow = shown = began = over = 0, farthest = 0, was_full = false;
        keeps_her_well(), life_of(her())->set_life(500, false), hold_attacks(it, "none of them");
        aeion.set_amount(100);
        stands_at(her(), it.at().x + side_of(it) * 1500, kFloor);
        return false;
    }
    if (since < 30) return false;
    if (since == 30) {
        at_first = game_camera(game_entities())->m_camera->m_object.place().x;
        it.life->set_life(it.ai->settings().preset_from(stage) * it.life->most() + 1, false);
        return hits(it, kPlasmaBeam, 1000, "head"), check(it.ai->m_preset == stage, name + " begins"), false;
    }
    seen.look();
    slow += game_speed() == 0.2f;
    if (!began && camera_now() == "RIDLEYPRESETCHANGE") {
        ++shown, farthest = std::max(farthest, std::fabs(game_camera(game_entities())->m_camera->m_object.place().x - at_first));
        was_full |= aeion.amount() == aeion.most();
    }
    if (since % 30 == 0) save("stage" + std::to_string(stage + 1) + "_" + std::to_string(10000 + since));
    if (g_cutscenes.plays()) {
        if (!began) began = since;
        if (const uint32_t now = since - began; skips) push(SDL_SCANCODE_RETURN, now == 60 || now == 61 || now == 80 || now == 81);
        return false;
    }
    if (!began) return false;
    if (!over) {
        over = since, push(SDL_SCANCODE_RETURN, false);
        std::printf("  %s: slow for %u steps, its camera there for %u, which went %.0f; %s: %s, %u steps\n", name.c_str(), slow, shown, double(farthest), seen.scene.c_str(), seen.takes.c_str(), over - began);
        check(slow == 26 && shown > 50 && shown < 60 && farthest > 100, name + ": time goes at a fifth for 26 steps as the camera goes to what flies out of him and back");
        check(was_full, name + ": the first Aeion that she takes then fills all of hers");
        check(seen.scene == (stage == 1 ? "ridley2" : "ridley3"), name + ": its scene follows");
        if (skips) check(over - began > 80 && over - began < 110, name + ": START pressed twice ends it, as it was seen before");
        else check(seen.takes == (stage == 1 ? kSecond : kThird), name + ": with all its takes");
    }
    if (since < over + 60) return false;
    tells("goes on");
    save("stage" + std::to_string(stage + 1) + "_goes_on");
    check(it && it.ai->m_preset == stage && is_on_foot(it) && it.life->life() > 0 && camera_now() == "BOSS" && game_speed() == 1, name + ": he is on foot, and the fight goes on");
    check(!is_ignored() && !life_of(her())->m_only_reacts && baby(), name + ": she can be moved and be hurt again, and the Baby is there");
    check(life_of(her())->life() == (stage == 1 ? 500 : 700), name + (stage == 1 ? ": her energy is what it was" : ": she has 200 energy more"));
    if (stage == 2) check(std::hypot(baby()->place.place().x - here().x, baby()->place.place().y - here().y) < 600, name + ": the Baby is free, and with her");
    return true;
}

// She dies, and "Continue" is chosen.
bool dies(uint32_t since) {
    static bool was_dead = false;
    press(kNone);
    if (since == 0) {
        was_dead = false;
        life_of(her())->set_life(1, false);
        Hit hit;
        hit.m_damage = 100;
        life_of(her())->hit(hit);
    }
    CIngameMenu& menu = static_cast<CIngameMenu&>(*g_game->m_menu_of_play.get());
    if (menu.m_state == CIngameMenu::kAfterDeath && !menu.m_is_changing) {
        WidgetEvent yes;
        menu.on_activated(yes);
    }
    was_dead |= life_of(her())->is_dead();
    if (since < 200 || !was_dead || life_of(her())->is_dead()) return false;
    check(!ridley_now() && here().y > 9000 && baby(), "she goes on before his room, he isn't there, and the Baby is with her");
    return true;
}
bool goes_in(uint32_t) { return keeps_her_well(), press(std::vector{kRight}), g_cutscenes.plays(); }
template <bool kSkips> bool first_scene(uint32_t since) {
    press(kNone);
    if (kSkips) push(SDL_SCANCODE_RETURN, since == 60 || since == 61 || since == 80 || since == 81);
    if (g_cutscenes.plays()) return false;
    const Ridley it = ridley_now();
    check((since < 110) == kSkips && it && it.ai->m_preset == 0 && it.life->life() == it.life->most(), kSkips ? "his coming is skipped, and he begins from the first" : "he comes");
    return true;
}
template <uint32_t kNumber, bool (*kStep)(uint32_t)> bool only(uint32_t since) { return first_number != kNumber || kStep(since); }
template <int kStage, bool kSkips> bool stage(uint32_t since) { return next_stage(since, kStage, kSkips); }

// His last blow, his death where he lies and the scene after it.
bool last_blow(uint32_t since) {
    static Seen seen;
    static bool was_there = false, was_seen = false;
    static uint32_t lies = 0;
    const Ridley it = ridley_now();
    if (since == 0) {
        press(kNone), keeps_her_well(), hold_attacks(it, "none of them");
        seen = {}, was_there = was_seen = false, lies = 0, goes_on_without_her = true;
        it.life->set_life(1, false), it.ai->m_was_drained[0] = it.ai->m_was_drained[1] = true;   // the Baby's part is another test's
        return hits(it, kPlasmaBeam, 1000, "head"), false;
    }
    if (since % 30 == 0) save("dead_" + std::to_string(10000 + since));
    seen.look();
    if (since == 1) check(it && plays(*it.own).rfind("deathgroundinit", 0) == 0, "at his last blow he falls");
    if (it && plays(*it.own) == "deathground") {
        if (!lies++) return false;
        const CEntity* const there = baby();
        was_there |= is_seen(her());
        was_seen |= there && is_seen(*there);
    }
    if (!is_mode("CREDITS") || g_game->m_scenario != StringId("s020_credits") || credits().m_seconds < 3.2f) return false;
    std::printf("  he dies for %u steps, then %s: %s; the credits after %u\n", lies, seen.scene.c_str(), seen.takes.c_str(), since);
    check(lies > 200 && !was_there && !was_seen, "neither she nor the Baby is seen as he lies there");
    check(seen.scene == "ridley4" && seen.takes == kLast, "his last scene follows, with all its takes");
    check(!ridley_now() && g_game->m_scenario == StringId("s020_credits"), "and the credits begin");
    return true;
}

bool to_title(uint32_t since) {
    static Seen seen;
    if (since == 0) seen = {}, credits().m_can_be_skipped = true;   // to be quick
    if (is_mode("CREDITS")) {
        const bool names = credits().m_picture_step < 5;
        push(SDL_SCANCODE_RETURN, names && since % 20 < 2 && !credits().m_goes_to_picture), push(kJumps, !names && since % 60 < 2);
        return false;
    }
    push(SDL_SCANCODE_RETURN, false);
    seen.look();
    push(SDL_SCANCODE_L, !g_cutscenes.plays() && !seen.takes.empty() && since % 60 < 2);   // the messages
    if (!is_mode("MAINMENU")) return false;
    push(SDL_SCANCODE_L, false);
    check(seen.scene == "postcredits" && seen.takes == "10", "after them the last scene plays, and then the title is there");
    return true;
}

const Part kParts[] = {
    {"goes in", 400, goes_in},
    {"the scene", 1200, first_scene<false>},
    {"the second stage", 2500, stage<1, false>},
    {"dies in it", 1500, only<2, dies>},
    {"goes in again", 1500, only<2, goes_in>},
    {"the scene, skipped", 300, only<2, first_scene<true>>},
    {"the second stage again", 600, only<2, stage<1, true>>},
    {"the third stage", 2500, stage<2, false>},
    {"dies in it", 1500, only<3, dies>},
    {"goes in again", 1500, only<3, goes_in>},
    {"the scene, skipped", 300, only<3, first_scene<true>>},
    {"the second stage again", 600, only<3, stage<1, true>>},
    {"the third stage again", 600, only<3, stage<2, true>>},
    {"his last blow", 3500, last_blow},
    {"to the title", 4000, to_title},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strikes), void(&changes), void(&stays_as_he_is), void(&his_fire);   // of other tests
    return play(16000, first_number == 1 ? 24 : first_number == 2 ? 34 : 43);
}
